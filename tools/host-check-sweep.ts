// The in-game check's two ways to run missions other than each map's own
// (tools/host-check.ts):
//
// --mission <name>  every map runs that one mission: aot_popfile is set to it
//                   in the release's cfg/sourcemod/aot.cfg for the run.
// --sweep           after the usual check of a map, the check plugin loads
//                   every mission of the catalogue the map offers, one after
//                   the other (tests/aot_host_check/sweep.inc), and this file
//                   reads the result of each from the console.
//
// A mission passes on a map when, a few seconds after AOT_LoadMission:
// - AOT took it (the native returned true and AOT_OnMissionLoaded named it)
//   and AOT_GetMission says it runs it;
// - TF2 runs its file (tf_objective_resource's m_iszMvMPopfileName);
// - TF2 counts as many waves as the catalogue (m_nMannVsMachineMaxWaveCount),
//   so TF2 read the whole file;
// - the console shows no complaint between the plugin's SWEEP-BEGIN line and
//   its SWEEP line ("Invalid Where argument", a template or attribute TF2
//   does not know, a file it cannot read).
//
// AOT_CHECK_TEAM=red or blu in the environment sets aot_team_start in the
// run's aot.cfg, so the humans (the stand-in) play that side on every map
// (the map sweep workflow, .github/workflows/map-sweep.yml, runs each side).

import { existsSync } from "node:fs";
import { readFile, writeFile } from "node:fs/promises";
import { join } from "node:path";

import { type AotFile, repoRoot } from "./aot-files";
import { defaultMission } from "./map-files";
import { CATALOGUE_FILE, readCatalogue } from "./mission-list";
import { missionNameProblem } from "./mission-survey";

/** Its presence turns the sweep on; its lines, if any, are the only missions swept. */
export const SWEEP_FILE = "addons/sourcemod/data/aot_host_check_sweep.txt";
const CONFIG_FILE = "cfg/sourcemod/aot.cfg";
/** Seconds one mission of a sweep takes: sweep.inc's SWEEP_SETTLE and TF2's round reset. */
export const SWEEP_SECONDS = 15;

export type SweepResult = {
	map: string;
	mission: string;
	result: "pass" | "fail";
	waves: number;
	expected: number;
	reason: string;
};

/** Words of a console line that say something went wrong. */
const COMPLAINT = /\b(?:invalid|unknown|failed|fails|could not|couldn't|can't|cannot|unable|error|missing|not found)\b/i;
/**
 * Lines that have those words on every map and say nothing about the mission:
 * the Steam connection of a LAN server, the game's own files, the nav mesh.
 * Every mission load restarts the round, and on a map that is not an MvM map
 * TF2 then says it has no item whitelist and no bomb hatch, and that the MvM
 * map's relays a wave would trigger are not there (AOT runs the wave without
 * them). The first Azure sweep showed these three on every pair.
 */
const NOISE =
	/steam|sv_lan|hibernat|\bVAC\b|master server|\.(?:vpk|mdl|vmt|vtf|wav|mp3|phy)\b|material|precache|\bnav\b|navigation|sound|item_whitelist|bomb delivery zone|can't find target entity '[^']*' for \w*Output/i;

/** A console line that tells of a problem with the mission just loaded; null when it does not. */
export function complaint(line: string): string | null {
	const text = line.trim();
	if (text === "" || text.includes("[HOSTCHECK]") || text.includes("[AOT TRACE]")) return null;
	return COMPLAINT.test(text) && !NOISE.test(text) ? text : null;
}

/**
 * Each mission of a sweep, in the order run. A pass of the plugin's own
 * checks turns into a fail when the console complained meanwhile.
 */
export function readSweep(log: string): SweepResult[] {
	const results: SweepResult[] = [];
	let heard: string[] = [];
	for (const line of log.split(/\r?\n/)) {
		if (/\[HOSTCHECK\] SWEEP-BEGIN /.test(line)) {
			heard = [];
			continue;
		}
		const match = /\[HOSTCHECK\] SWEEP map=(\S+) mission=(\S+) result=(pass|fail) waves=(-?\d+)\/(-?\d+) reason=(.*)$/.exec(line);
		if (match === null) {
			const said = complaint(line);
			if (said !== null) heard.push(said);
			continue;
		}
		const result: SweepResult = {
			expected: Number(match[5]),
			map: match[1] as string,
			mission: match[2] as string,
			reason: (match[6] as string).trim(),
			result: match[3] as "pass" | "fail",
			waves: Number(match[4]),
		};
		if (heard.length > 0) {
			const said = `the console said: ${heard.slice(0, 3).join(" | ").slice(0, 300)}`;
			result.reason = result.result === "pass" ? said : `${result.reason}; ${said}`;
			result.result = "fail";
		}
		results.push(result);
		heard = [];
	}
	return results;
}

/** The line the lanes and tools/mission-collect.ts read, one a mission and map. */
export const sweepLine = (entry: SweepResult) =>
	`SWEEP map=${entry.map} mission=${entry.mission} result=${entry.result} waves=${entry.waves}/${entry.expected} reason=${entry.reason}`;

/** How often a player's !missions after a switch opened a menu with a mission in it (sweep.inc's OpenSweepMenu). */
export const menusOpened = (log: string): number => [...log.matchAll(/\[AOT\] mission menu for a bot: [1-9]\d* choices/g)].length;

/** Prints the sweep; false when a mission failed or a swept map did not finish its sweep. */
export function reportSweep(log: string, maps: readonly string[]): boolean {
	const results = readSweep(log);
	for (const entry of results) console.log(sweepLine(entry));
	let ok = results.every((entry) => entry.result === "pass");
	for (const map of maps) {
		if (!new RegExp(`\\[HOSTCHECK\\] SWEEP-DONE map=${map.replaceAll(/[.*+?^${}()|[\]\\]/g, "\\$&")} `).test(log)) {
			const last = results.filter((entry) => entry.map === map).at(-1);
			console.log(`FAIL  ${map}, sweep: did not finish${last ? ` (last done: ${last.mission})` : ""}`);
			ok = false;
		}
	}
	const menus = menusOpened(log);
	if (results.length > 0) console.log(`${menus < results.length ? "FAIL" : "pass"}  mission menu: opened again after ${menus} of ${results.length} switches`);
	ok &&= menus >= results.length;
	let missions = 0;
	let seconds = 0;
	for (const match of log.matchAll(/\[HOSTCHECK\] SWEEP-DONE map=(\S+) missions=(\d+) seconds=(\d+)/g)) {
		missions += Number(match[2]);
		seconds += Number(match[3]);
		console.log(`sweep ${match[1]}: ${match[2]} missions in ${match[3]} s`);
	}
	const passed = results.filter((entry) => entry.result === "pass").length;
	const each = missions > 0 ? `, ${(seconds / missions).toFixed(1)} s a mission` : "";
	console.log(`sweep: ${passed} of ${results.length} missions x maps pass${each}`);
	return ok;
}

export type MissionRunOptions = { catalogue: string; defaultMission: string; mission: string; sweep: boolean; sweepMissions: string[] };

/**
 * The files a run installs over the release: the sweep switch, the catalogue
 * when the release has none yet, and aot.cfg with the chosen mission
 * (--mission) and aot_default_mission. That is the plugin's fallback mission
 * unless --default-mission names another or "random", so a check plays the
 * same missions each time. Written under out.
 */
export async function missionRunFiles(options: MissionRunOptions, release: string, out: string): Promise<AotFile[]> {
	const files: AotFile[] = [];
	if (options.sweep) {
		const list = join(out, "sweep.txt");
		await writeFile(list, options.sweepMissions.map((name) => `${name}\n`).join(""));
		files.push({ from: list, to: SWEEP_FILE });
		const catalogue = options.catalogue || join(repoRoot, CATALOGUE_FILE);
		// The release's own catalogue is what the server offers; another only when it has none.
		if ((options.catalogue || !existsSync(join(release, CATALOGUE_FILE))) && existsSync(catalogue)) {
			files.push({ from: catalogue, to: CATALOGUE_FILE });
		}
	}
	if (existsSync(join(release, CONFIG_FILE))) {
		const config = join(out, "aot.cfg");
		let text = await readFile(join(release, CONFIG_FILE), "utf8");
		if (options.mission) {
			if (!/^aot_popfile\s/m.test(text)) throw new Error(`${CONFIG_FILE} of the release does not set aot_popfile`);
			text = text.replace(/^aot_popfile\s.*$/m, `aot_popfile "${options.mission}"`);
		}
		const fallback = options.defaultMission || (await defaultMission(repoRoot));
		if (fallback !== "random" && missionNameProblem(fallback)) throw new Error(missionNameProblem(fallback));
		const line = `aot_default_mission "${fallback}"`;
		text = /^aot_default_mission\s/m.test(text) ? text.replace(/^aot_default_mission\s.*$/m, line) : `${text.trimEnd()}\n${line}\n`;
		const team = process.env.AOT_CHECK_TEAM ?? "";
		if (team && team !== "red" && team !== "blu") throw new Error(`AOT_CHECK_TEAM is red or blu, not ${team}`);
		if (team) text = `${text.replace(/^aot_team_start\s.*$/m, "").trimEnd()}\naot_team_start "${team}"\n`;
		await writeFile(config, text);
		files.push({ from: config, to: CONFIG_FILE });
	}
	return files;
}

/** Seconds more the run may take: every mission of the catalogue on every map. */
export function sweepSeconds(options: MissionRunOptions, maps: number): number {
	if (!options.sweep) return 0;
	const missions = options.sweepMissions.length || (readCatalogue(options.catalogue || undefined)?.length ?? 0);
	return maps * missions * SWEEP_SECONDS;
}
