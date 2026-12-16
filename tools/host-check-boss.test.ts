import { expect, test } from "bun:test";

import { bossProblems, readBosses } from "./host-check-boss";

const one = (fields: string) => {
	const boss = readBosses(`[HOSTCHECK] BOSS map=pl_upward ${fields}\r\n`).get("pl_upward");
	if (!boss) throw new Error("no report read");
	return boss;
};

test("a boss with its bar and health that moves, is hurt and dies passes", () => {
	expect(bossProblems(one("came=1 robot_team=1 giant=1 bar=1 health=35000 moved=900 hit=1000 died=1 after=2 going=1"))).toEqual([]);
});

test("a boss that never came is one problem", () => {
	expect(bossProblems(one("came=0 robot_team=0 giant=0 bar=0 health=0 moved=0 hit=0 died=0 after=0 going=0"))).toEqual(["no boss came"]);
});

test("each fault of a boss is named", () => {
	expect(bossProblems(one("came=1 robot_team=0 giant=0 bar=0 health=300 moved=0 hit=0 died=0 after=0 going=0"))).toHaveLength(8);
	expect(bossProblems(one("came=1 robot_team=1 giant=1 bar=1 health=35000 moved=900 hit=1000 died=1 after=0 going=1"))).toEqual(["no robot came after the boss died"]);
});
