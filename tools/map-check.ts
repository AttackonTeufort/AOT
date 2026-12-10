// What is wrong with the map files of a folder laid out like tf/, and with
// the missions they list, found without a server: the rules the plugin
// applies when a map loads (tools/map-files.ts, tools/mission-survey.ts).
//
// Used by the command line check (tools/check-maps.ts) and the agent tools
// (tools/agent/).

import { existsSync } from "node:fs";
import { join } from "node:path";

import { repoRoot } from "./aot-files";
import { defaultMission, type MapFile, missionPopfile, readMapFiles } from "./map-files";
import { findMissingBases, POPULATION_DIR, shippedFolders } from "./mission-survey";
import { loadPopfile } from "./popfile-kv";
import { waitProblems } from "./popfile-waves";

/** The list of maps built into TF2 that the site keeps (site/scripts/vanilla-maps.ts). */
export const BUILT_IN_LIST = "site/src/data/vanilla-maps.json";

export type MapFileCheck = {
	map: string;
	missions: string[];
	/** What the plugin would refuse or ignore, one line of text each. */
	problems: string[];
	removals: number;
	spawns: number;
};

/** What is wrong with one mission a map lists; empty when its files are all there. */
export function missionProblems(map: string, mission: string, root: string): string[] {
	const folders = shippedFolders(root);
	const popfile = missionPopfile(map, mission, folders);
	if (popfile === null) {
		return [`mission ${mission} has no file: ${POPULATION_DIR}/${mission}.pop or the shared template is missing`];
	}
	const problems = findMissingBases(popfile, folders).missing.map(
		(base) => `mission ${mission} (${popfile}) needs #base ${base}, which is neither in ${POPULATION_DIR} nor in TF2`
	);
	const { schedule } = loadPopfile(folders, popfile, new Map(), new Set());
	return [...problems, ...waitProblems(schedule).map((problem) => `mission ${mission} (${popfile}) ${problem}`)];
}

/** One map file with every problem it has: its own lines, its name and its missions. */
export function checkMapFile(file: MapFile, root: string): MapFileCheck {
	const problems = [...file.problems];
	if (!/^[a-z0-9_.-]+$/.test(file.map)) {
		problems.push("the file's name must be the map's name in lower case (letters, digits, _, - and .)");
	}
	for (const mission of file.missions) {
		problems.push(...missionProblems(file.map, mission, root));
	}
	return {
		map: file.map,
		missions: file.missions,
		problems,
		removals: file.removeNames.length + file.removeClasses.length,
		spawns: file.spawns.length,
	};
}

/** Every map file of a folder laid out like tf/, checked. A pack's own missions come before the ones AOT ships. */
export async function checkMapFiles(root: string): Promise<MapFileCheck[]> {
	return (await readMapFiles(root)).map((file) => checkMapFile(file, root));
}

/**
 * The mission every map without one of its own runs (aot_default_mission):
 * its file and #base files must ship, or no such map would run as AOT.
 */
export async function checkDefaultMission(): Promise<{ mission: string; problems: string[] }> {
	const mission = await defaultMission(repoRoot);
	const folders = [join(repoRoot, POPULATION_DIR)];
	const problems = existsSync(join(repoRoot, POPULATION_DIR, `${mission}.pop`))
		? findMissingBases(mission, folders).missing.map((base) => `needs #base ${base}, which is neither in ${POPULATION_DIR} nor in TF2`)
		: [`has no file: ${POPULATION_DIR}/${mission}.pop is missing`];
	return { mission, problems };
}

/** The maps built into TF2, by the site's list. */
export async function builtInMaps(): Promise<Set<string>> {
	return new Set(((await Bun.file(join(repoRoot, BUILT_IN_LIST)).json()) as { map: string }[]).map((entry) => entry.map));
}

/**
 * The map files AOT ships that are not for a map built into TF2: files for
 * Workshop maps live in assets/_workshop-maps, outside the release.
 */
export async function shippedFilesNotBuiltIn(): Promise<{ builtIn: number; others: string[] }> {
	const builtIn = await builtInMaps();
	const others = (await readMapFiles(repoRoot)).map((file) => file.map).filter((map) => !builtIn.has(map));
	return { builtIn: builtIn.size, others };
}
