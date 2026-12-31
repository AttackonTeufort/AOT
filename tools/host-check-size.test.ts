import { describe, expect, test } from "bun:test";

import { readBadSizes, readMapSizeShrinks, readRobotSizes, reportRobotSizes } from "./host-check-size";

const WAVE = (map: string, wave: number, normal: number, bad: number, giants: number) =>
	`[AOT TRACE] robot_size_wave map=${map} wave=${wave} normal=${normal} bad=${bad} giants=${giants}`;
const BAD = (map: string) => `[AOT TRACE] robot_size_bad map=${map} client=4 scale=1.75 remembered=1.75 mission=1.00`;

describe("robot sizes", () => {
	test("waves add up per map", () => {
		const sizes = readRobotSizes([WAVE("pl_upward", 1, 20, 0, 2), WAVE("pl_upward", 2, 30, 0, 3), WAVE("cp_dustbowl", 1, 12, 0, 0)].join("\n"));
		expect(sizes.get("pl_upward")).toEqual({ waves: 2, normal: 50, bad: 0, giants: 5 });
		expect(sizes.get("cp_dustbowl")).toEqual({ waves: 1, normal: 12, bad: 0, giants: 0 });
	});

	test("normal robots at their own size pass", () => {
		expect(reportRobotSizes([WAVE("pl_upward", 1, 20, 0, 2), WAVE("pl_upward", 2, 30, 0, 3)].join("\r\n"))).toBe(true);
	});

	test("a log without size lines passes", () => {
		expect(reportRobotSizes("")).toBe(true);
	});

	test("a normal robot at a giant's size fails, even put right", () => {
		expect(reportRobotSizes([WAVE("pl_upward", 1, 20, 1, 2)].join("\n"))).toBe(false);
		expect(reportRobotSizes([BAD("pl_upward"), WAVE("pl_upward", 1, 20, 0, 2)].join("\n"))).toBe(false);
	});

	test("a size the map gave the taker of its flag passes", () => {
		const byMap = "[AOT TRACE] robot_size_map map=ctf_crasher client=5 scale=3.00 remembered=0.00 mission=1.00";
		expect(reportRobotSizes([byMap, WAVE("ctf_crasher", 1, 36, 0, 0)].join("\n"))).toBe(true);
	});

	test("a normal robot shrunk from the size of the map's flag fails", () => {
		const shrunk = (own: 0 | 1) => `[AOT TRACE] robot_fit client=11 from=3.00 to=1.29 map_size=${own} where=free of the slope or wall it spawned in`;
		const map = "[HOSTCHECK] RESULT map=ctf_crasher active=1";
		expect(readMapSizeShrinks([map, shrunk(1)].join("\r\n"))).toEqual([{ map: "ctf_crasher", line: shrunk(1).slice("[AOT TRACE] ".length) }]);
		expect(reportRobotSizes([map, shrunk(1), WAVE("ctf_crasher", 1, 41, 0, 0)].join("\n"))).toBe(false);
		expect(reportRobotSizes([map, shrunk(0), WAVE("ctf_crasher", 1, 41, 0, 0)].join("\n"))).toBe(true);
	});

	test("the wrong sizes are read line by line", () => {
		expect(readBadSizes([BAD("pl_upward"), "other", BAD("cp_dustbowl")].join("\r\n"))).toEqual([
			"robot_size_bad map=pl_upward client=4 scale=1.75 remembered=1.75 mission=1.00",
			"robot_size_bad map=cp_dustbowl client=4 scale=1.75 remembered=1.75 mission=1.00",
		]);
	});
});
