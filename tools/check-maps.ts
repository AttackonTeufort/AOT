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
// The rules are in tools/map-check.ts, which the agent tools use too. On a
// server the same check is the admin command sm_aot_check [map].
// tools/ci.ts runs this for the shipped files and the example pack. Exit
// code 1 when a file has a problem.

import { relative, resolve } from "node:path";

import { repoRoot } from "./aot-files";
import { BUILT_IN_LIST, checkDefaultMission, checkMapFiles, shippedFilesNotBuiltIn } from "./map-check";
import { MAP_FILE_DIR } from "./map-files";
import { WORKSHOP_LIST } from "./workshop-list";

/** Checks the map files of one folder. Returns how many have a problem. */
async function checkFolder(root: string, list: boolean): Promise<number> {
	const label = relative(process.cwd(), root) || ".";
	const files = await checkMapFiles(root);
	if (files.length === 0) {
		console.log(`${label}: no map files in ${MAP_FILE_DIR}`);
		return 1;
	}
	for (const file of files) {
		if (file.problems.length > 0) {
			console.log(`FAIL  ${file.map}.ini`);
			for (const problem of file.problems) {
				console.log(`        ${problem}`);
			}
		} else if (list) {
			const missions = file.missions.length > 0 ? file.missions.join(", ") : "no mission of its own (runs the default mission)";
			console.log(`ok    ${file.map}.ini: ${missions}; ${file.spawns} spawn points, ${file.removals} removals`);
		}
	}
	const bad = files.filter((file) => file.problems.length > 0).length;
	const withMission = files.filter((file) => file.missions.length > 0).length;
	console.log(`${label}: ${files.length} map ${files.length === 1 ? "file" : "files"}, ${withMission} listing a mission, ${bad} with problems`);
	return bad;
}

/** Says whether the default mission is complete. Returns how many problems it has. */
async function reportDefaultMission(): Promise<number> {
	const { mission, problems } = await checkDefaultMission();
	for (const problem of problems) {
		console.log(`FAIL  the default mission ${mission} ${problem}`);
	}
	if (problems.length === 0) {
		console.log(`the default mission ${mission} (aot_default_mission) is complete`);
	}
	return problems.length;
}

/** Says whether every shipped map file is for a built-in map or a listed Workshop map. Returns how many are not. */
async function reportBuiltIn(): Promise<number> {
	const { builtIn, others, workshop } = await shippedFilesNotBuiltIn();
	for (const map of others) {
		console.log(`FAIL  ${map}.ini is for neither a map built into TF2 (${BUILT_IN_LIST}) nor a Workshop map on ${WORKSHOP_LIST}; put it in a map pack`);
	}
	if (others.length === 0) {
		console.log(`every shipped map file is for one of the ${builtIn} maps built into TF2 or the ${workshop} Workshop maps`);
	}
	return others.length;
}

async function main() {
	const args = process.argv.slice(2);
	const list = args.includes("--list");
	const folders = args.filter((arg) => arg !== "--list").map((arg) => resolve(arg));
	let bad = await reportDefaultMission();
	if (folders.length === 0 || folders.includes(repoRoot)) {
		bad += await reportBuiltIn();
	}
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
