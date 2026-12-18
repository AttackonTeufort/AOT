import { describe, expect, test } from "bun:test";

import { expectedObjective, readGiantGrowth, reportGiantGrow, reportObjective } from "./host-check-objective";

const RESULT = (map: string) => `[HOSTCHECK] RESULT map=${map} active=1 mission=x wave=1 robots=10 moved=10 farthest=3000 mode=2 won=0`;
const OBJECTIVE = (map: string, name: string) => `L 12/18/2026 - 13:00:00: [aot.smx] AOT: the objective on ${map} is ${name} (payload, an AOT map)`;

describe("the map's objective", () => {
	test("map names call for the objective of their kind", () => {
		expect(expectedObjective("pl_upward")).toBe("payload");
		expect(expectedObjective("plr_hightower")).toBe("payload");
		expect(expectedObjective("ctf_2fort")).toBe("flag");
		expect(expectedObjective("koth_harvest_final")).toBe("hill");
		expect(expectedObjective("cp_dustbowl")).toBe("points");
		expect(expectedObjective("mvm_decoy")).toBe("bomb");
		expect(expectedObjective("arena_well")).toBeNull();
	});

	test("a payload map that says payload passes, one that says bomb fails", () => {
		expect(reportObjective([RESULT("pl_upward"), OBJECTIVE("pl_upward", "payload")].join("\n"))).toBe(true);
		expect(reportObjective([RESULT("pl_upward"), OBJECTIVE("pl_upward", "bomb")].join("\n"))).toBe(false);
	});

	test("an AOT map with no objective logged fails, and the last one logged counts", () => {
		expect(reportObjective(RESULT("pl_badwater"))).toBe(false);
		expect(reportObjective([RESULT("cp_dustbowl"), OBJECTIVE("cp_dustbowl", "none"), OBJECTIVE("cp_dustbowl", "points")].join("\n"))).toBe(true);
	});
});

describe("giants that grow outside their spawn room", () => {
	const small = "[AOT TRACE] giant_small map=pl_upward client=5 full=1.75";
	const grew = "L 12/18/2026 - 13:00:00: [aot.smx] AOT: Giant Heavy left its spawn room on pl_upward; grows from 1.00 to its full 1.75";

	test("counts by map, and growths the game skipped", () => {
		const log = [small, grew, "[AOT TRACE] giant_grown map=pl_upward client=5 scale=1.75 was=1.00"].join("\n");
		expect(readGiantGrowth(log).get("pl_upward")).toEqual({ forced: 1, grew: 1, outside: 0, small: 1 });
	});

	test("giants that got out small and never grew fail", () => {
		const outside = "[AOT TRACE] giant_outside map=pl_upward client=5";
		expect(reportGiantGrow([small, outside, grew].join("\n"))).toBe(true);
		expect(reportGiantGrow([small, outside].join("\n"))).toBe(false);
		expect(reportGiantGrow(small)).toBe(true);
		expect(reportGiantGrow("")).toBe(true);
	});
});
