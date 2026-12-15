import { expect, test } from "bun:test";

import { readTanks, tankProblems, tankSummary } from "./host-check-tank";

const one = (fields: string) => {
	const tank = readTanks(`[HOSTCHECK] TANK map=pl_upward ${fields}\r\n`).get("pl_upward");
	if (!tank) throw new Error("no report read");
	return tank;
};

test("a Tank at the cart with the health of the track ahead passes", () => {
	const tank = one("payload=1 ahead=48 health=5200 mission=10000 start=90 moved=700 skipped=0 there=1");
	expect(tankProblems(tank)).toEqual([]);
	expect(tankSummary(tank)).toBe("5200 of 10000 health with 48% of the track ahead, 90 units from the cart, moved 700");
});

test("a Tank near the end keeps a quarter of its health", () => {
	expect(tankProblems(one("payload=1 ahead=5 health=2500 mission=10000 start=0 moved=10 skipped=0 there=1"))).toEqual([]);
});

test("a map without a cart passes only without its Tank", () => {
	const left = one("payload=0 ahead=-1 health=0 mission=0 start=0 moved=0 skipped=1 there=0");
	expect(tankProblems(left)).toEqual([]);
	expect(tankSummary(left)).toBe("left out, there is no cart");
	expect(tankProblems(one("payload=0 ahead=-1 health=10000 mission=10000 start=0 moved=700 skipped=0 there=1"))).toHaveLength(1);
});

test("full health, a far start, no move and no Tank each fail", () => {
	expect(tankProblems(one("payload=1 ahead=48 health=10000 mission=10000 start=900 moved=0 skipped=0 there=1"))).toHaveLength(3);
	expect(tankProblems(one("payload=1 ahead=48 health=0 mission=0 start=0 moved=0 skipped=1 there=0"))).toEqual(["no Tank came on a payload map"]);
});
