import { expect, test } from "bun:test";

import { readStands, reportStands } from "./host-check-stands";

const line = (map: string, robot = "Giant Scout") =>
	`L 12/16/2026 - 11:25:45: [aot.smx] AOT: ${robot} stood in its spawn room on ${map}; moved from -2417 -1364 0 to -1662 -2675 -53 (nav, try 1)\r\n`;

test("counts the robots AOT moved out of their spawn room, by map", () => {
	expect([...readStands(line("pl_upward").repeat(3) + line("pl_badwater"))]).toEqual([
		["pl_upward", 3],
		["pl_badwater", 1],
	]);
});

test("many robots on one map fail, a wedged one does not", () => {
	expect(reportStands("")).toBe(true);
	expect(reportStands(line("pl_upward").repeat(4) + line("pl_badwater").repeat(4))).toBe(true);
	expect(reportStands(line("pl_upward").repeat(5))).toBe(false);
});

test("Spies wait in there for a place near a player", () => {
	expect(reportStands(line("koth_viaduct", "Spy").repeat(11))).toBe(true);
});
