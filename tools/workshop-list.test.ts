// The rules of AOT's Workshop map list (tools/workshop-list.ts): a map Valve
// added to TF2 is a built-in map and must not be on the list too.
//
//   bun test tools

import { describe, expect, test } from "bun:test";
import { join } from "node:path";

import { coreMapName, type WorkshopMap, WORKSHOP_LIST, workshopProblems } from "./workshop-list";

const ROOT = join(import.meta.dir, "..");
const BUILT_IN = [
	{ map: "koth_cascade", name: "Cascade" },
	{ map: "cp_gullywash_final1", name: "Gullywash" },
	{ map: "koth_bagel_event", name: "Cauldron" },
	{ map: "koth_viaduct", name: "Viaduct" },
];
const entry = (map: string, name: string, workshopId = "454299390"): WorkshopMap => ({ map, name, workshopId });

describe("coreMapName", () => {
	test("drops the prefix and every version tail", () => {
		expect(coreMapName("cp_gullywash_final1")).toBe("gullywash");
		expect(coreMapName("koth_cascade_rc1a")).toBe("cascade");
		expect(coreMapName("pl_hydropower_event")).toBe("hydropower");
		expect(coreMapName("cp_orange_x3")).toBe("orange_x3");
		expect(coreMapName("koth_wubwubwub_remix_vip")).toBe("wubwubwub_remix_vip");
	});
});

describe("workshopProblems", () => {
	test("passes a map TF2 does not have", () => {
		expect(workshopProblems([entry("koth_occult_rc5", "Occult")], BUILT_IN)).toEqual([]);
	});

	test("refuses an older version of a built-in map", () => {
		expect(workshopProblems([entry("koth_cascade_rc1a", "Cascade")], BUILT_IN)).toEqual([
			"koth_cascade_rc1a: TF2 has this map built in already, as koth_cascade",
		]);
		expect(workshopProblems([entry("cp_gullywash_rc3", "Gullywash")], BUILT_IN)).toHaveLength(1);
	});

	test("refuses a map TF2 has under another file name", () => {
		expect(workshopProblems([entry("koth_cauldron_rc2", "Cauldron")], BUILT_IN)).toEqual([
			"koth_cauldron_rc2: TF2 has a map named Cauldron built in already (koth_bagel_event)",
		]);
	});

	test("refuses a map or a Workshop item listed twice", () => {
		const problems = workshopProblems([entry("koth_occult_rc5", "Occult"), entry("koth_occult_rc5", "Occult")], BUILT_IN);
		expect(problems).toEqual(["koth_occult_rc5: on the list twice", "koth_occult_rc5: Workshop item 454299390 is on the list twice"]);
	});

	test("refuses a file name AOT does not turn into Mann vs. Machine, and a bad item number", () => {
		expect(workshopProblems([entry("mvm_ghost_town", "Ghost Town")], BUILT_IN)).toHaveLength(1);
		expect(workshopProblems([entry("koth_occult_rc5", "Occult", "12")], BUILT_IN)).toEqual(["koth_occult_rc5: 12 is not a Workshop item number"]);
	});
});

describe("AOT's Workshop list", () => {
	test("has no map that is built into TF2, by file name or by name", async () => {
		const maps = (await Bun.file(join(ROOT, WORKSHOP_LIST)).json()) as WorkshopMap[];
		const builtIn = (await Bun.file(join(ROOT, "site/src/data/vanilla-maps.json")).json()) as { map: string; name: string }[];
		expect(maps.length).toBeGreaterThan(0);
		expect(workshopProblems(maps, builtIn)).toEqual([]);
	});
});
