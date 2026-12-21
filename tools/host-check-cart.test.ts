import { describe, expect, test } from "bun:test";

import { readCartGoals, readRoundCarts, reportCartGoal } from "./host-check-objective";

const RESULT = (map: string) => `[HOSTCHECK] RESULT map=${map} active=1 mission=x wave=1 robots=10 moved=10 farthest=3000 mode=2 won=0`;
const LINE = (text: string) => `L 12/21/2026 - 13:00:00: [aot.smx] AOT: ${text}`;
const ROUND = (map: string, carts: string) =>
	LINE(`${map} round 1: plays Payload (0 points in play, 0 owned by RED and 0 by BLU, ${carts}); the map plays Payload`);
const GOAL = (map: string, kind = "cart") => LINE(`the robots on ${map} go for the ${kind} (point index -1) at -3702 -960 30`);

describe("the cart on payload maps", () => {
	test("reads the cart goals and the most carts on in a round, by map", () => {
		const log = [
			ROUND("pl_goldrush", "1 carts on (0 RED, 0 BLU, 1 of no team)"),
			ROUND("pl_goldrush", "0 carts on (0 RED, 0 BLU, 0 of no team)"),
			ROUND("plr_hightower", "2 carts on (1 RED, 1 BLU, 0 of no team)"),
			GOAL("pl_goldrush"),
			GOAL("cp_dustbowl", "point"),
		].join("\n");
		expect(readRoundCarts(log)).toEqual(
			new Map([
				["pl_goldrush", 1],
				["plr_hightower", 2],
			]),
		);
		expect(readCartGoals(log)).toEqual(new Set(["pl_goldrush"]));
	});

	test("a cart of no team counted and pushed passes", () => {
		const log = [RESULT("pl_embargo"), ROUND("pl_embargo", "1 carts on (0 RED, 0 BLU, 1 of no team)"), GOAL("pl_embargo")];
		expect(reportCartGoal(log.join("\n"))).toBe(true);
	});

	test("issue #72: a round that counts no cart on, or robots that never go for it, fail", () => {
		// The round line before the fix counted only RED's and BLU's carts.
		const uncounted = [RESULT("pl_embargo"), ROUND("pl_embargo", "0 carts on (0 RED, 0 BLU)"), GOAL("pl_embargo")];
		expect(reportCartGoal(uncounted.join("\n"))).toBe(false);
		const ignored = [RESULT("pl_embargo"), ROUND("pl_embargo", "1 carts on (0 RED, 0 BLU, 1 of no team)"), GOAL("pl_embargo", "player")];
		expect(reportCartGoal(ignored.join("\n"))).toBe(false);
	});

	test("maps that are not payload, or did not run as AOT, are not judged", () => {
		expect(reportCartGoal([RESULT("cp_dustbowl"), GOAL("cp_dustbowl", "point")].join("\n"))).toBe(true);
		expect(reportCartGoal(ROUND("pl_upward", "0 carts on (0 RED, 0 BLU, 0 of no team)"))).toBe(true);
	});
});
