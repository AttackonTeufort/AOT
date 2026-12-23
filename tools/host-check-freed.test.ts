import { expect, test } from "bun:test";

import { freedProblems, freedSummary, readFreed } from "./host-check-freed";

const good = "attack=1 first=16/16 won=16/16 waiting=0 lost=16/16 let=1 moving=3/3 opened=16/16";
const read = (fields: string) => readFreed(`x\n[HOSTCHECK] FREED map=cp_outpost ${fields}\r\n`).get("cp_outpost") as ReadonlyMap<string, string>;

test("gates shut before every wave and humans that can move pass", () => {
	expect(freedProblems(read(good))).toEqual([]);
	expect(freedSummary(read(good))).toBe(
		"BLU's gate doors before wave 1: 16 of 16 shut, after a won wave: 16 of 16 shut, after a lost one: 16 of 16 shut, 16 of 16 opened as a wave began; 3 of 3 BLU humans could move; a frozen one was let go",
	);
	expect(freedProblems(read(good.replace("won=16/16 waiting=0", "won=14/16 waiting=2")))).toEqual([]);
});

test("a map without gates, or a moment that did not come, passes", () => {
	const none = "attack=1 first=0/0 won=0/0 waiting=0 lost=-1/-1 let=-1 moving=1/1 opened=-1/-1";
	expect(freedProblems(read(none))).toEqual([]);
	expect(freedSummary(read(none))).toContain("before wave 1: none, after a won wave: none, after a lost one: not seen;");
});

test("gates that stay shut in a wave fail", () => {
	expect(freedProblems(read(good.replace("opened=16/16", "opened=0/16")))).toEqual(["none of BLU's 16 shut gate doors opened as a wave began"]);
	expect(freedProblems(read(good.replace("opened=16/16", "opened=6/16")))).toEqual([]);
});

test("an open gate or a held human fails", () => {
	expect(freedProblems(read(good.replace("won=16/16", "won=8/16")))).toEqual(["8 of BLU's 16 gate doors stood open after a won wave"]);
	expect(freedProblems(read(good.replace("let=1 moving=3/3", "let=0 moving=2/3")))).toEqual([
		"1 of 3 BLU humans could not move as a wave began",
		"a BLU human frozen as the wave began stayed frozen",
	]);
});
