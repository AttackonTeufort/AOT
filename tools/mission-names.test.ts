// The names of the mission menu (tools/mission-names.ts): each mission of a
// map once, and the shipped list has no two that read the same.
//
//   bun test tools

import { describe, expect, test } from "bun:test";

import { repoRoot } from "./aot-files";
import { readMapFiles } from "./map-files";
import { buildCatalog, type CatalogMission } from "./mission-catalog";
import { nameProblems, shownMissions, shownName, tf2Spelling } from "./mission-names";

const mission = (name: string, label: string, more: Partial<CatalogMission> = {}): CatalogMission => ({
	label,
	map: "",
	name,
	robots: 10,
	source: name.startsWith("mvm_") ? "tf2" : "aot",
	tanks: 0,
	tier: "adv",
	waves: 3,
	...more,
});

const mech = [mission("adv_mech", "Mech"), mission("mvm_mech", "Mech", { tanks: 4 })];
const shown = (missions: CatalogMission[], map: string, listed: string[], carts: boolean) =>
	shownMissions(missions, map, listed, carts).map((entry) => `${entry.name}: ${shownName(entry, carts)}`);

describe("shownMissions", () => {
	test("a payload map shows the version with Tanks, marked, and the one without", () => {
		expect(shown(mech, "", [], true)).toEqual(["adv_mech: Mech", "mvm_mech: Mech [Tanks]"]);
	});

	test("another map shows one version and no mark", () => {
		expect(shown(mech, "", [], false)).toEqual(["adv_mech: Mech"]);
		expect(shown([mission("mvm_decoy", "Doe's Drill", { tanks: 2 })], "", [], false)).toEqual(["mvm_decoy: Doe's Drill"]);
	});

	test("the same waves twice are one entry, AOT's, wherever it is in the list", () => {
		const metro = [mission("mvm_metro", "Metro"), mission("adv_metro", "Metro")];
		expect(shown(metro, "", [], true)).toEqual(["adv_metro: Metro"]);
	});

	test("a map with its own copy shows only that one, the others show the general one", () => {
		const all = [...mech, mission("cp_foundry_adv_mech", "Mech", { map: "cp_foundry" })];
		for (const carts of [false, true]) {
			expect(shown(all, "cp_foundry", [], carts)).toEqual(["cp_foundry_adv_mech: Mech"]);
			expect(shown(all, "cp_foundry", ["cp_foundry_adv_mech"], carts)).toEqual(["cp_foundry_adv_mech: Mech"]);
		}
		expect(shown(all, "cp_gorge", [], false)).toEqual(["adv_mech: Mech"]);
		expect(shown(mech, "pl_upward", ["pl_upward_adv_mech"], true)).toEqual(["pl_upward_adv_mech: Mech"]);
	});
});

describe("nameProblems", () => {
	test("names two missions a player could not tell apart", () => {
		expect(nameProblems([mission("adv_mech", "Mech"), mission("exp_mech", "Mech", { tier: "exp" })], [])).toContain('any map: adv_mech and exp_mech are both "Mech"');
	});

	test("a version may not be left out when its waves differ", () => {
		expect(nameProblems([mission("adv_mech", "Mech"), mission("mvm_mech", "Mech", { robots: 12 })], [])).toHaveLength(1);
		expect(nameProblems(mech, [])).toEqual([]);
	});
});

test("AOT's missions take TF2's spelling", () => {
	const labels = tf2Spelling([mission("adv_cad", "Ctrl Alt Destruction"), mission("mvm_cad", "Ctrl+Alt+Destruction"), mission("adv_other", "Other")]);
	expect(labels.map((entry) => entry.label)).toEqual(["Ctrl+Alt+Destruction", "Ctrl+Alt+Destruction", "Other"]);
});

test("no map shows two missions under one name", async () => {
	expect(nameProblems(buildCatalog(), await readMapFiles(repoRoot))).toEqual([]);
});
