// Checks map files and the missions they list, without a server, so a map
// or a map pack can be checked before it is put on one:
//
//   bun tools/check-maps.ts                    the map files AOT ships
//   bun tools/check-maps.ts <folder>...        also a map pack: a folder laid
//                                              out like tf/ (see examples/map-pack)
//   bun tools/check-maps.ts --list             also print every map that passes
//
// For each addons/sourcemod/configs/aot/maps/<map>.ini it reports what the
// plugin would refuse or ignore (the same rules, tools/map-files.ts): lines
// that are not "key = value", unknown sections and keys, spawn points that
// are not "x y z" or "x y z yaw", and missions whose population file, or one
// of its #base files, is missing. A pack may list missions AOT ships: their
// files are looked for in the pack first, then in this checkout. TF2's own
// robot templates (robot_standard.pop, robot_giant.pop, robot_gatebot.pop)
// count as present.
//
// On a server the same check is the admin command sm_aot_check [map].
// tools/ci.ts runs this for the shipped files and the example pack. Exit
// code 1 when a file has a problem.

import { existsSync } from "node:fs";
import { join, relative, resolve } from "node:path";

import { popfileBases, repoRoot, STOCK_TEMPLATES } from "./aot-files";
import { MAP_FILE_DIR, missionPopfile, readMapFiles } from "./map-files";

const POPULATION = "scripts/population";

/** The #base files a population file needs, through its #base files, that are in none of the folders. */
async function missingBases(popfile: string, folders: readonly string[], seen = new Set<string>()): Promise<string[]> {
	const name = popfile.toLowerCase().endsWith(".pop") ? popfile : `${popfile}.pop`;
	if (seen.has(name.toLowerCase())) {
		return [];
	}
	seen.add(name.toLowerCase());
	const folder = folders.find((candidate) => existsSync(join(candidate, name)));
	if (folder === undefined) {
		return STOCK_TEMPLATES.has(name.toLowerCase()) ? [] : [name];
	}
	const missing: string[] = [];
	for (const base of await popfileBases(join(folder, name))) {
		missing.push(...(await missingBases(base, folders, seen)));
	}
	return missing;
}

/** Checks the map files of one folder. Returns how many have a problem. */
async function checkFolder(root: string, list: boolean): Promise<number> {
	const label = relative(process.cwd(), root) || ".";
	const files = await readMapFiles(root);
	if (files.length === 0) {
		console.log(`${label}: no map files in ${MAP_FILE_DIR}`);
		return 1;
	}
	// A pack's own missions first, then the ones AOT ships.
	const folders = [...new Set([join(root, POPULATION), join(repoRoot, POPULATION)])];
	let bad = 0;
	let withMission = 0;
	for (const file of files) {
		const problems = [...file.problems];
		if (file.map !== file.map.toLowerCase() || !/^[a-z0-9_.-]+$/.test(file.map)) {
			problems.push("the file's name must be the map's name in lower case (letters, digits, _, - and .)");
		}
		for (const mission of file.missions) {
			const popfile = missionPopfile(file.map, mission, folders);
			if (popfile === null) {
				problems.push(`mission ${mission} has no file: ${POPULATION}/${mission}.pop or the shared template is missing`);
				continue;
			}
			for (const base of await missingBases(popfile, folders)) {
				problems.push(`mission ${mission} (${popfile}) needs #base ${base}, which is neither in ${POPULATION} nor in TF2`);
			}
		}
		withMission += file.missions.length > 0 ? 1 : 0;
		if (problems.length > 0) {
			bad++;
			console.log(`FAIL  ${file.map}.ini`);
			for (const problem of problems) {
				console.log(`        ${problem}`);
			}
		} else if (list) {
			const missions = file.missions.length > 0 ? file.missions.join(", ") : "no mission (stays a normal map)";
			console.log(`ok    ${file.map}.ini: ${missions}; ${file.spawns.length} spawn points, ${file.removeNames.length + file.removeClasses.length} removals`);
		}
	}
	console.log(`${label}: ${files.length} map ${files.length === 1 ? "file" : "files"}, ${withMission} with a mission, ${bad} with problems`);
	return bad;
}

async function main() {
	const args = process.argv.slice(2);
	const list = args.includes("--list");
	const folders = args.filter((arg) => arg !== "--list").map((arg) => resolve(arg));
	let bad = 0;
	for (const root of folders.length > 0 ? folders : [repoRoot]) {
		bad += await checkFolder(root, list);
	}
	if (bad > 0) {
		process.exitCode = 1;
	}
}

try {
	await main();
} catch (error) {
	console.error(error instanceof Error ? error.message : String(error));
	process.exitCode = 1;
}
