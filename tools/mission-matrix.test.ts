import { expect, test } from "bun:test";
import { join } from "node:path";

import { repoRoot } from "./aot-files";
import { type CatalogueMission, isOffered, parseCatalogue } from "./mission-list";
import { catalogueProblems, checkMission, checkPair, COMMON_SPAWN_NAMES, type MatrixMap, type MissionCheck, matrixCsv, matrixSummary, spawnNamesIn, supportedMaps } from "./mission-matrix";
import { surveyMission } from "./mission-survey";

const mission = (fields: Partial<CatalogueMission> = {}): CatalogueMission => ({ label: "Test", map: "", name: "adv_test", robots: 100, source: "aot", tanks: 0, tier: "adv", waves: 3, ...fields });
const map = (fields: Partial<MatrixMap> = {}): MatrixMap => ({ kind: "normal", map: "ctf_2fort", payload: false, placed: new Set(), route: null, spawns: null, ...fields });
const checked = (fields: Partial<MissionCheck> = {}, entry = mission()): MissionCheck => ({ mission: entry, problems: [], spawnNames: [], tankOnlyWaves: [], ...fields });

test("the catalogue is read as stream A writes it", () => {
	const text = `"missions"\n{\n\t"adv_bone_shaker"\n\t{\n\t\t"label" "Bone Shaker"\n\t\t"tier" "ADV"\n\t\t"source" "aot"\n\t\t"waves" "7"\n\t\t"robots" "312"\n\t\t"tanks" "2"\n\t\t"map" "CP_Foundry"\n\t}\n}\n`;
	const [entry] = parseCatalogue(text);
	expect(entry).toEqual({ label: "Bone Shaker", map: "cp_foundry", name: "adv_bone_shaker", robots: 312, source: "aot", tanks: 2, tier: "adv", waves: 7 });
	expect(isOffered(entry as CatalogueMission, "cp_foundry")).toBe(true);
	expect(isOffered(entry as CatalogueMission, "ctf_2fort")).toBe(false);
});

test("the supported maps are the site's two lists, each with its payload mode", () => {
	const maps = supportedMaps();
	expect(new Set(maps.map((entry) => entry.map)).size).toBe(maps.length);
	expect(maps.find((entry) => entry.map === "pl_badwater")?.payload).toBe(true);
	expect(maps.find((entry) => entry.map === "ctf_2fort")?.payload).toBe(false);
	expect(maps.some((entry) => entry.map.startsWith("mvm_"))).toBe(false);
});

test("a mission made for one map is offered only there", () => {
	const bound = checked({}, mission({ map: "cp_foundry" }));
	expect(checkPair(bound, map(), new Set()).result).toBe("n/a");
	expect(checkPair(bound, map({ map: "cp_foundry" }), new Set()).result).toBe("pass");
});

test("maps AOT never runs, and maps with nowhere for robots to spawn, fail", () => {
	expect(checkPair(checked(), map({ kind: "mvm", map: "mvm_decoy" }), new Set()).result).toBe("fail");
	expect(checkPair(checked(), map({ kind: "unplayable", map: "tr_walkway" }), new Set()).result).toBe("fail");
	expect(checkPair(checked(), map({ spawns: "none" }), new Set()).reason).toContain("nowhere");
	expect(checkPair(checked(), map({ spawns: "blu" }), new Set()).result).toBe("pass");
});

test("a mission's own problem fails it on every map", () => {
	const cell = checkPair(checked({ problems: ["#base x.pop is missing"] }), map(), new Set());
	expect(cell).toMatchObject({ reason: "#base x.pop is missing", result: "fail" });
});

test("spawn names beyond the spare points fail; a few use spare points", () => {
	const names = (count: number) => Array.from({ length: count }, (_, index) => `spawnbot_extra${index}`);
	expect(checkPair(checked({ spawnNames: names(9) }), map(), COMMON_SPAWN_NAMES).result).toBe("fail");
	const few = checkPair(checked({ spawnNames: names(2) }), map(), COMMON_SPAWN_NAMES);
	expect(few.result).toBe("pass");
	expect(few.notes).toContain("spare points");
	// Names the map file places, or the map gets at load, need no spare point.
	const placed = checkPair(checked({ spawnNames: names(9) }), map({ placed: new Set(names(9)) }), COMMON_SPAWN_NAMES);
	expect(placed).toMatchObject({ notes: "", result: "pass" });
});

test("Tanks are removed off payload maps; a mission of Tanks only has nothing left", () => {
	const tanks = mission({ tanks: 2, waves: 3 });
	const off = checkPair(checked({ tankOnlyWaves: [2] }, tanks), map(), new Set());
	expect(off.result).toBe("pass");
	expect(off.notes).toContain("Tanks removed");
	expect(off.notes).toContain("wave 2");
	expect(checkPair(checked({}, tanks), map({ map: "pl_badwater", payload: true }), new Set()).notes).toBe("");
	expect(checkPair(checked({}, tanks), map({ payload: true, route: false }), new Set()).notes).toContain("track was not found");
	expect(checkPair(checked({ tankOnlyWaves: [1, 2, 3] }, tanks), map(), new Set()).result).toBe("fail");
});

test("a shipped mission reads clean, and a wrong wave count or a missing file is caught", () => {
	const file = join(repoRoot, "scripts/population/int_big_apple_barricade.pop");
	const waves = surveyMission(file).waves.length;
	expect(checkMission(mission({ name: "int_big_apple_barricade", waves })).problems).toEqual([]);
	expect(checkMission(mission({ name: "int_big_apple_barricade", waves: waves + 1 })).problems.join()).toContain("the catalogue says");
	expect(checkMission(mission({ name: "adv_no_such_mission" })).problems.join()).toContain("no file");
	expect(checkMission(mission({ source: "tf2", waves: 0 })).problems).toEqual(["the catalogue gives it no waves"]);
	expect(checkMission(mission({ source: "steam" })).problems.join()).toContain("neither aot nor tf2");
});

test("the catalogue as a whole: names twice, a map nobody supports", () => {
	const problems = catalogueProblems([mission(), mission({ name: "ADV_test" }), mission({ map: "cp_nowhere", name: "cp_nowhere_x" })], ["ctf_2fort"]);
	expect(problems).toHaveLength(2);
});

test("spawn names are read line by line, as the plugin's catalogue reads them", () => {
	expect(spawnNamesIn(`Where spawnbot\n\t"Where" "Spawnbot_Left" // a comment\nWhere ahead\nClosestPoint flankers`).sort()).toEqual(["flankers", "spawnbot", "spawnbot_left"]);
});

test("the CSV quotes what needs it, and the summary counts", () => {
	const cells = [checkPair(checked(), map(), new Set()), checkPair(checked({ problems: ['a "quoted", reason'] }), map(), new Set())];
	expect(matrixCsv(cells)).toContain('"a ""quoted"", reason"');
	expect(matrixSummary(cells)[0]).toStartWith("2 pairs offered: 1 pass");
});
