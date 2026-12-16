// One map file full of the cases where a reader could go wrong: a byte order
// mark, CRLF line ends, numbers StringToFloat would take, quotes, names that
// are unsafe or too long, and lines longer than the plugin reads. The offline
// reader's tests (tools/map-files.test.ts) and the in-game check
// (tools/host-check.ts, which has the plugin's sm_aot_check read the same
// file) must find a problem on exactly the same lines.

import { INI_LIMITS, parseMapFile } from "./map-files";

/** The map name the file is saved under on the test server. No such map exists. */
export const CASES_MAP = "aot_host_check_cases";

const LINES = [
	"﻿[spawns]",
	"spawnbot = -1227.54 2196.81 -350.97",
	"spawnbot_giant = .5 +2 3. 90",
	"a = 1e3 2 3",
	"b = 0x10 2 3",
	"c = nan 2 3",
	"d = inf 2 3",
	'e = "1" 2 3',
	"f = 1 2",
	"g = 1 2 3 4 5",
	`h = ${"1".repeat(INI_LIMITS.spawnNumber + 1)} 2 3`,
	`i = ${"1".repeat(INI_LIMITS.spawnNumber)} 2 3`,
	`; a long comment is still a comment ${"x".repeat(INI_LIMITS.line * 2)}`,
	`j = 1 2 3 ; a long tail makes the line too long ${"x".repeat(INI_LIMITS.line)}`,
	"../up = 1 2 3",
	"[ Missions ]",
	"mission = ../x",
	"fixed = maybe",
	`mission = ${"m".repeat(INI_LIMITS.mission + 1)}`,
	"name = a",
	"[remove]",
	"target = x",
	'name = "',
	"class = ",
	`name = ${"v".repeat(INI_LIMITS.value + 1)}`,
	`${"k".repeat(INI_LIMITS.key + 1)} = v`,
	"= no key",
	"no equals sign",
	"[other]",
	"x = 1",
];

/** The file's text, with Windows line ends. */
export const CASES_TEXT = `${LINES.join("\r\n")}\r\n`;

/** The lines, from 1, where a reader must find a problem, by tools/map-files.ts. */
export function expectedProblemLines(): number[] {
	return parseMapFile(CASES_MAP, CASES_TEXT).problems.map((problem) => Number(/^line (\d+):/.exec(problem)?.[1]));
}

/**
 * The lines the plugin's sm_aot_check found a problem on, from a server
 * console log; null when the log has no sm_aot_check of the cases file.
 */
export function pluginProblemLines(log: string): number[] | null {
	const start = log.indexOf(`[AOT] ${CASES_MAP}: configs/aot/maps/${CASES_MAP}.ini`);
	if (start === -1) {
		return null;
	}
	const end = log.indexOf(`[AOT] ${CASES_MAP}: `, start + 1);
	const block = log.slice(start, end === -1 ? undefined : end);
	return [...block.matchAll(/\[AOT\] {3}problem: line (\d+):/g)].map((match) => Number(match[1]));
}
