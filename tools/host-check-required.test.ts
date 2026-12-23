import { expect, test } from "bun:test";

import { readSpared, sparedProblems, sparedSummary } from "./host-check-required";

const good = "support=1 seen=1 alive=20 watch=20 died=0 left=6 attack=1";
const read = (fields: string) => readSpared(`x\n[HOSTCHECK] SPARED map=cp_outpost ${fields}\r\n`).get("cp_outpost") as ReadonlyMap<string, string>;

test("a human who lives on after the last needed robot passes", () => {
	expect(sparedProblems(read(good))).toEqual([]);
	expect(sparedSummary(read(good))).toBe("the human lived on with 6 robots left (alive 20 of 20 seconds)");
});

test("a human TF2 kills fails", () => {
	expect(sparedProblems(read(good.replace("died=0", "died=9")))).toEqual(["the world killed the human 9 times once the robots the wave needs were gone"]);
});

test("a wave that ends with its last needed robot passes while the human lives", () => {
	const ended = "support=1 seen=1 alive=0 watch=0 died=0 left=0 attack=1";
	expect(sparedProblems(read(ended))).toEqual([]);
	expect(sparedSummary(read(ended))).toBe("no support robot was left, so the wave ended at once and the human lived");
	expect(sparedProblems(read(ended.replace("died=0", "died=1")))).toEqual([
		"the world killed the human 1 times once the robots the wave needs were gone",
	]);
});

test("a wave whose needed robots never went checks nothing and says so", () => {
	expect(sparedProblems(read("support=1 seen=0 alive=0 watch=0 died=0 left=0 attack=1"))).toEqual([
		"the robots the wave needs were never all gone, so nothing was checked",
	]);
	expect(sparedProblems(read("support=0 seen=0 alive=0 watch=0 died=0 left=0 attack=1"))).toEqual([]);
});

test("on RED no death by the world is allowed", () => {
	const red = "support=1 seen=0 alive=0 watch=0 died=0 left=0 attack=0";
	expect(sparedProblems(read(red))).toEqual([]);
	expect(sparedProblems(read(red.replace("died=0", "died=2")))).toEqual(["the world killed the human 2 times"]);
});
