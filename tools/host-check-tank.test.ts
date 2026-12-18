import { expect, test } from "bun:test";

import { readTanks, readTankSizes, tankProblems, tankSizeProblems, tankSummary } from "./host-check-tank";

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

test("a map without a cart passes only with no Tank in the mission", () => {
	const left = one("payload=0 ahead=-1 health=0 mission=0 start=0 moved=0 skipped=0 there=0 panel=0");
	expect(tankProblems(left)).toEqual([]);
	expect(tankSummary(left)).toBe("not in the mission, there is no cart");
	expect(tankProblems(one("payload=0 ahead=-1 health=10000 mission=10000 start=0 moved=700 skipped=0 there=1 panel=0"))).toHaveLength(1);
	// Taken out only as it spawned: the panel still showed it.
	expect(tankProblems(one("payload=0 ahead=-1 health=0 mission=0 start=0 moved=0 skipped=1 there=0 panel=2"))).toEqual([
		"the wave panel shows 2 Tank icons on a map without a cart",
		"a Tank came on a map without a cart",
	]);
});

test("full health, a far start, no move and no Tank each fail", () => {
	expect(tankProblems(one("payload=1 ahead=48 health=10000 mission=10000 start=900 moved=0 skipped=0 there=1"))).toHaveLength(3);
	expect(tankProblems(one("payload=1 ahead=48 health=0 mission=0 start=0 moved=0 skipped=1 there=0"))).toEqual(["no Tank came on a payload map"]);
});

test("a Tank is as big as its map's cart", () => {
	const log = (now: string, parts = "3/3", through = 2) =>
		`[AOT TRACE] aot_tank_size size=0.45 long=150 wide=70 high=85 full_long=330 full_wide=160 full_high=190 cart_long=140 cart_wide=70 cart_high=80\r\n[HOSTCHECK] TANKSIZE map=pl_upward when=spawn scale=0.45 ${now} parts=${parts} nodes=90 through=${through} through_full=31\r\n`;
	const problems = (text: string) => (readTankSizes(text).get("pl_upward") ?? []).map(tankSizeProblems);
	expect(problems(log("long=150 wide=70 high=85"))).toEqual([[]]);
	expect(problems(log("long=330 wide=160 high=190"))).toEqual([["it is 330 by 160, the cart 140 by 70"]]);
	expect(problems(log("long=150 wide=70 high=85", "1/3"))).toEqual([["1 of its 3 parts have its size"]]);
	expect(problems(log("long=150 wide=70 high=85", "3/3", 40))[0]).toHaveLength(1);
});
