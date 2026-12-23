import { expect, test } from "bun:test";

import { lockedProblems, lockedSummary, readLocked } from "./host-check-locked";

const good = "points=5 first=0 between=0 stood=5 took=0 wrong=0";
const read = (fields: string) => readLocked(`x\n[HOSTCHECK] LOCKED map=cp_sunshine ${fields}\r\n`).get("cp_sunshine") as ReadonlyMap<string, number>;

test("points locked until each wave begins pass", () => {
	expect(lockedProblems(read(good))).toEqual([]);
	expect(lockedSummary(read(good))).toBe("all 5 locked before wave 1 and between waves; a player on one captured nothing");
});

test("a moment that did not come passes", () => {
	const once = "points=1 first=0 between=-1 stood=0 took=0 wrong=-1";
	expect(lockedProblems(read(once))).toEqual([]);
	expect(lockedSummary(read(once))).toBe("all 1 locked before wave 1");
});

test("an open point, a capture or a lost lock fails", () => {
	expect(lockedProblems(read("points=5 first=5 between=3 stood=5 took=4 wrong=1"))).toEqual([
		"5 of 5 points were open before wave 1",
		"3 of 5 points were open between waves",
		"a point was being captured before wave 1",
		"1 points did not get their own lock back as a wave began",
	]);
});
