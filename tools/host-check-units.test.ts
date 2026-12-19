import { expect, test } from "bun:test";

import { readUnitTest, reportUnitTests, UNIT_TESTS } from "./host-check-units";

const line = (name: string, cases: number, failed: number) => `L 12/19/2026 - 10:00:00: [UNITTEST] ${name} cases=${cases} failed=${failed}\r\n`;

test("a unit test's line is read", () => {
	expect(readUnitTest(line("tank_scale", 30, 0), "tank_scale")).toEqual({ cases: 30, failed: 0 });
	expect(readUnitTest(line("command_words", 23, 1), "command_words")).toEqual({ cases: 23, failed: 1 });
	expect(readUnitTest(line("tank_scale", 30, 0), "command_words")).toBeNull();
	expect(readUnitTest("nothing here", "tank_scale")).toBeNull();
});

test("every unit test must run and pass", () => {
	const all = UNIT_TESTS.map((unit) => line(unit.name, 10, 0)).join("");
	expect(reportUnitTests(all)).toBe(true);
	expect(reportUnitTests(line("tank_scale", 10, 0))).toBe(false);
	expect(reportUnitTests(UNIT_TESTS.map((unit) => line(unit.name, 10, unit.name === "command_words" ? 1 : 0)).join(""))).toBe(false);
	expect(reportUnitTests(UNIT_TESTS.map((unit) => line(unit.name, 0, 0)).join(""))).toBe(false);
});

test("the stage name check has its unit test", () => {
	expect(UNIT_TESTS.map((unit) => unit.name)).toContain("command_words");
});
