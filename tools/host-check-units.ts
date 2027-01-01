// The plugin's unit tests in the host check: small test plugins
// (addons/sourcemod/scripting/tests) that include one of AOT's pure includes,
// run every case once as the test server loads them and print
//   [UNITTEST] <name> cases=<run> failed=<failed>
// after one "[UNITTEST] <name> FAIL ..." line for each case that failed.
// Built here, installed by host-check.ts, read and reported with the Tank
// (host-check-tank.ts).

import { join } from "node:path";

import type { AotFile } from "./aot-files";
import { COMPILERS, compilePlugin } from "./sourcemod";

export type UnitTest = { name: string; plugin: string; label: string };

/** Every unit test: its name in the log, its plugin in tests/, and what it checks. */
export const UNIT_TESTS: readonly UnitTest[] = [
	{ name: "tank_scale", plugin: "aot_tank_scale_test", label: "Tank scale" },
	{ name: "command_words", plugin: "aot_command_words_test", label: "Command words" },
	{ name: "stuck_places", plugin: "aot_stuck_places_test", label: "Places robots get stuck" },
	{ name: "nav_climb", plugin: "aot_nav_climb_test", label: "Ways up too high for robots" },
	{ name: "reach", plugin: "aot_reach_test", label: "Robots' route search" },
	{ name: "team_vote", plugin: "aot_team_vote_test", label: "Side vote" },
	{ name: "mode_early", plugin: "aot_mode_early_test", label: "Mode set before the map" },
];

/** The unit tests, built for the test server. */
export async function buildUnitTests(out: string): Promise<AotFile[]> {
	const files: AotFile[] = [];
	for (const unit of UNIT_TESTS) {
		const smx = join(out, `${unit.plugin}.smx`);
		await compilePlugin(COMPILERS[0], `tests/${unit.plugin}.sp`, smx);
		files.push({ from: smx, to: `addons/sourcemod/plugins/${unit.plugin}.smx` });
	}
	return files;
}

/** A unit test's line: cases run and failed; null when it did not run. */
export function readUnitTest(log: string, name: string): { cases: number; failed: number } | null {
	const match = new RegExp(`\\[UNITTEST\\] ${name} cases=(\\d+) failed=(\\d+)`).exec(log);
	return match ? { cases: Number(match[1]), failed: Number(match[2]) } : null;
}

/** Prints one line for each unit test, and each case that failed; true when every one ran and passed. */
export function reportUnitTests(log: string): boolean {
	let fine = true;
	for (const unit of UNIT_TESTS) {
		const result = readUnitTest(log, unit.name);
		const passed = result !== null && result.cases > 0 && result.failed === 0;
		fine &&= passed;
		for (const line of log.match(new RegExp(`\\[UNITTEST\\] ${unit.name} FAIL [^\\r\\n]*`, "g")) ?? []) console.log(`FAIL  ${line.slice("[UNITTEST] ".length)}`);
		console.log(result === null ? `FAIL  ${unit.label} unit test: it did not run` : `${passed ? "pass" : "FAIL"}  ${unit.label} unit test: ${result.cases - result.failed} of ${result.cases} cases pass`);
	}
	return fine;
}
