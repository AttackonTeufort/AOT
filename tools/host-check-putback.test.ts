import { expect, test } from "bun:test";

import { putbackProblems, putbackSummary, readPutbacks } from "./host-check-putback";

const good = "how=put_back rounds=0 at_win=3120 after=0 doors=0 rooms=0 points=0 captured=1/1 gates=2/2 cart=3765/3400";
const read = (fields: string) => readPutbacks(`x\n[HOSTCHECK] PUTBACK map=pl_upward ${fields}\r\n`).get("pl_upward") as ReadonlyMap<string, string>;

test("a map put back with no restart passes", () => {
	expect(putbackProblems(read(good))).toEqual([]);
	expect(putbackSummary(read(good))).toBe(
		"put back from 3120 units with no round restart; points taken 1 then 1, doors opened 2 then 2, cart pushed 3765 then 3400 units"
	);
});

test("a cart that never moved has nothing to put back", () => {
	const none = read("how=skipped rounds=0 at_win=0 after=0 doors=0 rooms=0 points=0 captured=0/0 gates=0/0 cart=0/0");
	expect(putbackProblems(none)).toEqual([]);
	expect(putbackSummary(none)).toStartWith("nothing to put back");
});

test("names what did not come back", () => {
	expect(putbackProblems(read(good.replace("put_back rounds=0", "restart rounds=1")))).toEqual(["the round restarted in its place (the log says why)"]);
	expect(putbackProblems(read(good.replace("rounds=0", "rounds=1")))).toEqual(["the round started 1 times between the waves"]);
	expect(putbackProblems(read(good.replace("after=0", "after=900").replace("doors=0", "doors=2")))).toEqual([
		"the cart was 900 units from its start when wave 2 began",
		"2 doors were not as in wave 1",
	]);
	expect(putbackProblems(read(good.replace("2/2", "2/0").replace("3765/3400", "3765/10")))).toEqual([
		"the robots did not push the cart in wave 2",
		"the first point opened 2 doors in wave 1 and none in wave 2",
	]);
});

test("a map that keeps the round restart passes only with it", () => {
	const restart = read(good.replace("put_back rounds=0", "restart rounds=1"));
	expect(putbackProblems(restart, "pl_frontier_final")).toEqual([]);
	expect(putbackSummary(restart, "pl_frontier_final")).toBe("this map keeps the round restart");
	expect(putbackProblems(restart, "pl_upward")).toEqual(["the round restarted in its place (the log says why)"]);
});
