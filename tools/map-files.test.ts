// The map file rules of tools/map-files.ts, which must read a file the way
// the plugin does (scripting/aot/ini.inc, map_file.inc). The plugin side of
// the same cases runs in the game: tools/host-check.ts.
//
//   bun test tools

import { describe, expect, test } from "bun:test";

import { CASES_MAP, CASES_TEXT, expectedProblemLines, pluginProblemLines } from "./map-file-cases";
import { INI_LIMITS, parseIni, parseMapFile } from "./map-files";

const file = (...lines: string[]) => parseMapFile("cp_test", lines.join("\n"));

describe("parseIni", () => {
	test("reads sections, keys and values, and skips comments", () => {
		const lines = parseIni("; head\n[Missions]\nmission = a ; why\n// note\n# note\n[ spawns ]\nspawnbot = 1 2 3");
		expect(lines.map(({ key, section, value }) => [section, key, value])).toEqual([
			["missions", "mission", "a"],
			["spawns", "spawnbot", "1 2 3"],
		]);
	});

	test("skips the byte order mark and reads CRLF files", () => {
		const lines = parseIni("﻿[spawns]\r\nspawnbot = 1 2 3\r\n");
		expect(lines).toHaveLength(1);
		expect(lines[0]?.section).toBe("spawns");
		expect(lines[0]?.number).toBe(2);
	});

	test("takes one pair of quotes off a value and leaves a lone quote", () => {
		const [quoted, lone] = parseIni('[remove]\nname = "door a"\nname = "');
		expect(quoted?.value).toBe("door a");
		expect(lone?.value).toBe('"');
	});

	test("a long comment is still a comment", () => {
		expect(parseIni(`; ${"x".repeat(INI_LIMITS.line * 2)}\n[missions]\nmission = a`)).toHaveLength(1);
	});

	test("a line, key or value longer than the plugin reads is too long, and counts as one line", () => {
		const lines = parseIni(
			[
				"[remove]",
				`name = ${"x".repeat(INI_LIMITS.line)}`,
				`${"k".repeat(INI_LIMITS.key + 1)} = v`,
				`name = ${"v".repeat(INI_LIMITS.value + 1)}`,
				`name = ${"v".repeat(INI_LIMITS.value)}`,
			].join("\n")
		);
		expect(lines.map((line) => [line.number, line.tooLong])).toEqual([
			[2, true],
			[3, true],
			[4, true],
			[5, false],
		]);
	});

	test("fixed = yes or no in [missions] fixes the map's first mission", () => {
		expect(file("[missions]", "mission = a", "fixed = yes").fixed).toBe(true);
		expect(file("[missions]", "fixed = No").fixed).toBe(false);
		expect(file("[missions]", "mission = a").fixed).toBeUndefined();
		expect(file("[missions]", "fixed = 1").problems).toEqual(['line 2: fixed is yes or no, not "1"']);
	});

	test("trims ASCII white space only, as SourceMod does", () => {
		expect(parseIni("[remove]\nname = a ")[0]?.value).toBe("a ");
	});
});

describe("the cases file the plugin reads in the in-game check", () => {
	test("has a problem on exactly these lines", () => {
		expect(expectedProblemLines()).toEqual([4, 5, 6, 7, 8, 9, 10, 11, 14, 15, 17, 18, 19, 20, 22, 24, 25, 26, 27, 28, 30]);
		expect(parseMapFile(CASES_MAP, CASES_TEXT).spawns.map((spawn) => spawn.name)).toEqual([
			"spawnbot",
			"spawnbot_giant",
			"i",
		]);
	});

	test("the plugin's lines are read from its sm_aot_check answer", () => {
		const log = [
			`[AOT] ${CASES_MAP}: configs/aot/maps/${CASES_MAP}.ini`,
			"[AOT]   problem: the map itself (maps/x.bsp) is not on this server",
			"[AOT]   problem: line 4: a = \"1e3 2 3\" is not \"x y z\" or \"x y z yaw\"",
			"[AOT]   problem: line 29: [other] is not a section AOT reads (missions, spawns, starts, remove)",
			`[AOT] ${CASES_MAP}: 3 problems`,
			"[AOT]   problem: line 99: from another check",
		].join("\n");
		expect(pluginProblemLines(log)).toEqual([4, 29]);
		expect(pluginProblemLines("nothing")).toBeNull();
	});
});

describe("parseMapFile", () => {
	test("the first mission is the start mission, each once", () => {
		const map = file("[missions]", "mission = cp_test_a", "mission = b", "mission = cp_test_a");
		expect(map.missions).toEqual(["cp_test_a", "b"]);
		expect(map.problems).toEqual([]);
	});

	test("spawn points take plain numbers only", () => {
		const map = file(
			"[spawns]",
			"spawnbot = -1227.54 2196.81 -350.97",
			"spawnbot_giant = .5 +2 3. 90",
			"a = 1e3 2 3",
			"b = 0x10 2 3",
			"c = nan 2 3",
			"d = inf 2 3",
			'e = "1" 2 3',
			"f = 1 2",
			"g = 1 2 3 4 5",
			`h = ${"1".repeat(INI_LIMITS.spawnNumber + 1)} 2 3`
		);
		expect(map.spawns.map((spawn) => spawn.name)).toEqual(["spawnbot", "spawnbot_giant"]);
		expect(map.spawns[1]).toEqual({ name: "spawnbot_giant", origin: [0.5, 2, 3], yaw: 90 });
		expect(map.problems).toHaveLength(8);
	});

	test("the robots of either side can start outside their base", () => {
		const map = file("[starts]", "BLU = 1 2 3", "red = 4 5 6 180", "green = 1 2 3", "red = 1 2");
		expect(map.starts).toEqual([
			{ name: "blu", origin: [1, 2, 3], yaw: 0 },
			{ name: "red", origin: [4, 5, 6], yaw: 180 },
		]);
		expect(map.problems.map((problem) => problem.split(":")[0])).toEqual(["line 4", "line 5"]);
	});

	test("refuses unsafe, unknown and too long names", () => {
		const map = file(
			"[missions]",
			"mission = ../x",
			`mission = ${"m".repeat(INI_LIMITS.mission + 1)}`,
			"name = a",
			"[spawns]",
			"../up = 1 2 3",
			"[remove]",
			"target = x",
			'name = "',
			"class = ",
			"[other]",
			"x = 1"
		);
		expect(map.missions).toEqual([]);
		expect(map.problems.map((problem) => problem.split(":")[0])).toEqual([
			"line 2",
			"line 3",
			"line 4",
			"line 6",
			"line 8",
			"line 10",
			"line 12",
		]);
	});
});
