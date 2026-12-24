import { describe, expect, test } from "bun:test";

import {
	expectedObjective,
	MAX_FIELD_SHRINKS,
	readFieldShrinks,
	readGiantGrowth,
	reportFieldShrinks,
	reportGiantGrow,
	reportObjective,
} from "./host-check-objective";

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
		expect(readGiantGrowth(log).get("pl_upward")).toEqual({ forced: 1, grew: 1, outside: 0, small: 1, waits: 0 });
	});

	test("giants that got out small and never grew fail", () => {
		const outside = "[AOT TRACE] giant_outside map=pl_upward client=5";
		const waits = "[AOT TRACE] giant_waits map=pl_upward client=5 x=1 y=2 z=3";
		expect(reportGiantGrow([small, outside, waits, grew].join("\n"))).toBe(true);
		expect(reportGiantGrow([small, outside, waits].join("\n"))).toBe(false);
		// The wave ended as it stepped out (cp_badlands, pl_frontier_final).
		expect(reportGiantGrow([small, outside].join("\n"))).toBe(true);
		expect(reportGiantGrow(small)).toBe(true);
		expect(reportGiantGrow("")).toBe(true);
	});
});

describe("giants shrunk out on the map", () => {
	const shrink = (map: string, client: number, count: number) =>
		`[AOT TRACE] robot_field_shrink map=${map} client=${client} count=${count} kept=${count > 1 ? 1 : 0}`;

	test("the most shrinks one giant got in a life, by map", () => {
		const log = [
			shrink("cp_process_final", 5, 1),
			shrink("cp_process_final", 5, 2),
			shrink("cp_process_final", 7, 1),
			shrink("cp_badlands", 3, 1),
		];
		expect(readFieldShrinks(log.join("\n"))).toEqual(
			new Map([
				["cp_process_final", 2],
				["cp_badlands", 1],
			]),
		);
	});

	test("down every size after one regrowth passes; the grow-and-wedge loop fails", () => {
		const capped = [1, 2, 3].map((count) => shrink("cp_process_final", 5, count)).join("\n");
		expect(reportFieldShrinks(capped)).toBe(true);
		expect(reportGiantGrow(capped)).toBe(true);
		// Issue #93: Giant Pyro shrank at five places in turn between BLU's spawn and the middle point.
		const loop = [1, 2, 3, 4, 5].map((count) => shrink("cp_process_final", 5, count)).join("\n");
		expect(reportFieldShrinks(loop)).toBe(false);
		expect(reportGiantGrow(loop)).toBe(false);
		expect(MAX_FIELD_SHRINKS).toBe(3);
	});
});
