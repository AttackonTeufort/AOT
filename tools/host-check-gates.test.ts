import { expect, test } from "bun:test";

import { gatesProblems, readGates } from "./host-check-gates";

const GOOD = "[HOSTCHECK] GATES map=pl_upward wave=1 gates=6 looks=9 open_between=0 open_at_start=0 open_after=6 names=a,b";
const problems = (line: string) => (readGates(line).get("pl_upward") ?? []).flatMap(gatesProblems);

test("gates that stay shut and then open have no problems", () => {
	expect(problems(`${GOOD}\r\n`)).toEqual([]);
});

test("a map with no gates has nothing to hold", () => {
	expect(problems(GOOD.replace("gates=6", "gates=0").replace("open_after=6", "open_after=0"))).toEqual([]);
});

test("says which gate state went wrong", () => {
	expect(problems(GOOD.replace("open_between=0", "open_between=2"))).toEqual(["wave 1: 2 of 6 gates were open between waves"]);
	expect(problems(GOOD.replace("open_at_start=0", "open_at_start=1"))).toEqual(["wave 1: 1 gates were open as the wave began"]);
	expect(problems(GOOD.replace("open_after=6", "open_after=0"))).toHaveLength(1);
	expect(problems(GOOD.replace("looks=9", "looks=0"))).toHaveLength(1);
});

test("keeps the waves of a map apart", () => {
	expect(readGates(`${GOOD}\n${GOOD.replace("wave=1", "wave=2")}`).get("pl_upward")).toHaveLength(2);
});
