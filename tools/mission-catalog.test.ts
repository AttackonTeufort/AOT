// The mission list (tools/mission-catalog.ts): how a file's name reads, how a
// mission's robots and Tanks are counted, the file's shape and order, and
// that the checked-in list matches the missions.
//
//   bun test tools

import { afterAll, describe, expect, test } from "bun:test";
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

import { MISSION_CATALOG, repoRoot } from "./aot-files";
import { buildCatalog, type CatalogMission, formatCatalog, missionCounts, readMissionName, sortCatalog, tf2Missions } from "./mission-catalog";
import { surveyMission } from "./mission-survey";
import { readStrings } from "./tf2-missions";

const mission = (name: string, tier: string, label: string, source: "aot" | "tf2" = "aot"): CatalogMission => ({
	label,
	map: "",
	name,
	robots: 10,
	source,
	tanks: 0,
	tier,
	waves: 1,
});

describe("readMissionName", () => {
	test("a template is for every map", () => {
		expect(readMissionName("adv_bone_shaker")).toEqual({ label: "Bone Shaker", map: "", tier: "adv" });
		expect(readMissionName("666_wrath_of_the_gods")).toEqual({ label: "Wrath Of The Gods", map: "", tier: "666" });
	});

	test("a mission made for one map names it first", () => {
		expect(readMissionName("ctf_2fort_adv_overclock")).toEqual({ label: "Overclock", map: "ctf_2fort", tier: "adv" });
		expect(readMissionName("koth_viaduct_exp_cataclysm")).toEqual({ label: "Cataclysm", map: "koth_viaduct", tier: "exp" });
	});

	test("a name with no tier keeps every word", () => {
		expect(readMissionName("my_mission")).toEqual({ label: "My Mission", map: "", tier: "" });
	});
});

describe("missionCounts", () => {
	const root = mkdtempSync(join(tmpdir(), "mission-catalog-"));
	afterAll(() => rmSync(root, { force: true, recursive: true }));

	test("counts a Support WaveSpawn once and a Tank apart from the robots", () => {
		const folder = join(root, "scripts/population");
		mkdirSync(folder, { recursive: true });
		const file = join(folder, "norm_counting.pop");
		writeFileSync(
			file,
			`WaveSchedule
{
	StartingCurrency 400
	Wave
	{
		WaveSpawn { Where spawnbot TotalCount 20 SpawnCount 5 MaxActive 10 TFBot { Class Scout } }
		WaveSpawn { Where spawnbot TotalCount 8 Support 1 TFBot { Class Sniper } }
		WaveSpawn { TotalCount 1 Tank { Health 20000 StartingPathTrackNode tank_path_a } }
	}
	Wave
	{
		WaveSpawn { Where spawnbot TotalCount 2 TFBot { Class Heavyweapons Attributes UseBossHealthBar } }
	}
}
`
		);
		const survey = surveyMission(file, root);
		expect(survey.problems).toEqual([]);
		expect(missionCounts(survey)).toEqual({ robots: 30, tanks: 1, waves: 2 });
	});
});

describe("formatCatalog", () => {
	test("writes the contract's KeyValues", () => {
		const text = formatCatalog([{ ...mission("ctf_2fort_adv_overclock", "adv", 'Over"clock'), map: "ctf_2fort", robots: 312, tanks: 2, waves: 7 }]);
		expect(text.split("\n").filter((line) => !line.startsWith("//"))).toEqual([
			'"missions"',
			"{",
			'\t"ctf_2fort_adv_overclock"',
			"\t{",
			'\t\t"label"\t"Overclock"',
			'\t\t"tier"\t"adv"',
			'\t\t"source"\t"aot"',
			'\t\t"waves"\t"7"',
			'\t\t"robots"\t"312"',
			'\t\t"tanks"\t"2"',
			'\t\t"map"\t"ctf_2fort"',
			"\t}",
			"}",
			"",
		]);
	});

	test("sorts by tier, then label, with no tier last", () => {
		const sorted = sortCatalog([
			mission("x", "", "Alpha"),
			mission("666_a", "666", "A"),
			mission("exp_b", "exp", "B"),
			mission("mvm_decoy", "norm", "Doe's Drill", "tf2"),
			mission("adv_b", "adv", "b"),
			mission("adv_a", "adv", "A"),
			mission("int_z", "int", "Z"),
			mission("norm_a", "norm", "Apple"),
		]);
		expect(sorted.map((entry) => entry.name)).toEqual(["norm_a", "mvm_decoy", "int_z", "adv_a", "adv_b", "exp_b", "666_a", "x"]);
	});
});

describe("the checked-in list", () => {
	test("has TF2's own missions, none of them copied into the release", () => {
		const tf2 = tf2Missions();
		expect(tf2.length).toBeGreaterThan(0);
		for (const entry of tf2) {
			expect(entry.waves).toBeGreaterThan(0);
			expect(() => readFileSync(join(repoRoot, "scripts/population", `${entry.name}.pop`))).toThrow();
		}
	});

	test(`${MISSION_CATALOG} is what bun tools/mission-catalog.ts writes`, () => {
		const written = readFileSync(join(repoRoot, MISSION_CATALOG), "utf8").replaceAll("\r\n", "\n");
		expect(written).toBe(formatCatalog(buildCatalog()));
	});
});

describe("readStrings", () => {
	test("reads TF2's UTF-16 localisation file by token, in any case", () => {
		const text = '"lang"\n{\n"Tokens"\n{\n"TF_MvM_Map_Decoy"\t"Decoy"\n"TF_MVM_Challenge_Decoy1"\t"Doe\'s \\"Drill\\""\n}\n}\n';
		const bytes = new Uint8Array([0xff, 0xfe, ...new Uint8Array(Buffer.from(text, "utf16le"))]);
		const strings = readStrings(bytes);
		expect(strings.get("tf_mvm_map_decoy")).toBe("Decoy");
		expect(strings.get("tf_mvm_challenge_decoy1")).toBe('Doe\'s "Drill"');
	});
});
