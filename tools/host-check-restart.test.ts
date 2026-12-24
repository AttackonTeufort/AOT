import { describe, expect, test } from "bun:test";

import { readRestarts, restartProblems, restartSummary } from "./host-check-restart";

const GOOD =
	"[HOSTCHECK] RESTART map=pl_upward by=native early=0 called=1 again=0 wave=2/2 money=1650/18600/1650 speed=240/264/240 cart=320/0 points=1/0 flags=0/0 failed=1 won=0 ok=1";

describe("the wave restart report", () => {
	test("a wave that came back as it was has no problems", () => {
		const report = readRestarts(`${GOOD}\r\n`).get("pl_upward");
		expect(restartProblems(report)).toEqual([]);
		expect(restartSummary(report)).toContain("the native failed wave 2 once and it came back with $1650");
	});

	test("says what did not come back", () => {
		const bad = GOOD.replace("wave=2/2", "wave=2/1").replace("1650 speed=240/264/240", "400 speed=240/264/264").replace("points=1/0", "points=1/1").replace("failed=1", "failed=2");
		expect(restartProblems(readRestarts(bad).get("pl_upward"))).toEqual([
			"mvm_wave_failed fired 2 times, not once",
			"wave 2 came back as wave 1",
			"the $1650 from before the wave came back as $400",
			"the upgrades bought in the wave stayed",
			"1 points kept their new owner",
		]);
	});

	test("money TF2 pays once the wave is back is no fault of the restart, a wave's credits are", () => {
		const pack = readRestarts(`${GOOD} late=10`).get("pl_upward");
		expect(restartProblems(pack)).toEqual([]);
		expect(restartSummary(pack)).toContain("; TF2 paid $10 more after that");
		expect(restartSummary(readRestarts(GOOD).get("pl_upward"))).not.toContain("TF2 paid");
		expect(restartProblems(readRestarts(`${GOOD} late=400`).get("pl_upward"))).toEqual(["the $1650 from before the wave came back, then changed by $400"]);
		expect(restartProblems(readRestarts(`${GOOD} late=-1650`).get("pl_upward"))).toHaveLength(1);
	});

	test("the calls: none between waves, one in the wave", () => {
		const bad = GOOD.replace("early=0 called=1 again=0", "early=1 called=0 again=1");
		expect(restartProblems(readRestarts(bad).get("pl_upward"))).toHaveLength(3);
		// The admin command does not say what it did: called=-1.
		expect(restartProblems(readRestarts(GOOD.replace("called=1", "called=-1")).get("pl_upward"))).toEqual([]);
	});

	test("a map whose wave 2 never began has nothing to restart", () => {
		expect(restartProblems(undefined)).toEqual([]);
	});
});
