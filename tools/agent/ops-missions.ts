// The agent tools for missions: reading a population file, bringing one into
// a folder, and writing a new one.

import { existsSync } from "node:fs";
import { mkdtemp, readdir, readFile, rm, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { basename, dirname, join, resolve } from "node:path";

import { repoRoot } from "../aot-files";
import { writeFileAtomic } from "../atomic-write";
import { checkMapFiles } from "../map-check";
import { defaultMission, missionPopfile } from "../map-files";
import { findMissingBases, findMission, missionLabel, missionNameProblem, type MissionSurvey, ORIGINALS_DIR, POPULATION_DIR, shippedFolders, surveyMission } from "../mission-survey";
import { isCheckout, ROOT_PARAM, rootOf } from "./context";
import { type Args, flag, type Operation, text, ToolError } from "./registry";

const popfilesIn = async (folder: string) => (existsSync(folder) ? (await readdir(folder)).filter((name) => name.toLowerCase().endsWith(".pop")).sort() : []);
const nameOf = (file: string) => basename(file).replace(/\.pop$/i, "");

/** Which maps of a folder list each mission file, by the file's name without .pop. */
async function missionUsers(root: string): Promise<Map<string, string[]>> {
	const users = new Map<string, string[]>();
	for (const file of await checkMapFiles(root)) {
		for (const mission of file.missions) {
			const popfile = nameOf(missionPopfile(file.map, mission, shippedFolders(root)) ?? mission);
			users.set(popfile, [...(users.get(popfile) ?? []), file.map]);
		}
	}
	return users;
}

const missionsList: Operation = {
	command: ["missions"],
	description:
		"Lists the mission files a server with this folder would have: the folder's own (scripts/population/*.pop) and the ones AOT ships, each with its waves, its problems and the maps that list it. A file with no waves is a set of robot templates other missions name with #base. With originals, also names the AOT templates the repo keeps out of the release (assets/_popfiles/popfiles), which name robot files nobody has; mission_add can still bring one in.",
	name: "missions_list",
	params: [
		ROOT_PARAM,
		{ description: "Only missions whose name has this text.", name: "query", type: "string" },
		{ description: "Also list the AOT templates kept out of the release, which are not installed.", name: "originals", type: "boolean" },
	],
	run: async (args) => {
		const root = rootOf(args);
		const query = text(args, "query").toLowerCase();
		const users = await missionUsers(root);
		const seen = new Set<string>();
		const missions = [];
		for (const [folder, source] of [[join(root, POPULATION_DIR), "folder"], [join(repoRoot, POPULATION_DIR), "aot"]] as const) {
			if (source === "aot" && isCheckout(root)) continue;
			for (const file of await popfilesIn(folder)) {
				const name = nameOf(file);
				if (seen.has(name.toLowerCase()) || !name.toLowerCase().includes(query)) continue;
				seen.add(name.toLowerCase());
				const survey = surveyMission(join(folder, file), root);
				missions.push({
					label: survey.label,
					name,
					kind: survey.kind,
					problems: survey.problems,
					source: source === "folder" && isCheckout(root) ? "aot" : source,
					tier: survey.tier,
					usedBy: users.get(name) ?? [],
					waves: survey.waves.length,
				});
			}
		}
		const originals = flag(args, "originals")
			? (await popfilesIn(join(repoRoot, ORIGINALS_DIR)))
					.map(nameOf)
					.filter((name) => name.toLowerCase().includes(query) && !name.toLowerCase().startsWith("robot_"))
					.map((name) => ({ ...missionLabel("", name), name, ...(missionNameProblem(name) ? { needsNewName: true } : {}) }))
			: undefined;
		return { defaultMission: await defaultMission(repoRoot), missions, root, ...(originals ? { originals } : {}) };
	},
	summary: "List the missions a folder and AOT have",
	writes: false,
};

const MISSION_PARAM = {
	description: "The mission's name (adv_wormhole_wreck) or the path of a .pop file. A name is looked for in the folder, then in AOT, then in the original AOT templates.",
	name: "mission",
	positional: true,
	required: true,
	type: "string",
} as const;

function locate(args: Args, name: string) {
	// A .pop file named without a folder is one of the current folder, when it is there.
	const beside = name.toLowerCase().endsWith(".pop") && existsSync(name);
	const found = findMission(beside ? resolve(name) : name, rootOf(args));
	if (found === null) {
		throw new ToolError(`mission ${name} is not there: not a .pop file, not in ${POPULATION_DIR} of the folder or of AOT, and not one of the original templates (missions_list with originals names them)`);
	}
	return found;
}

const missionSurvey: Operation = {
	command: ["mission", "survey"],
	description:
		"Reads a mission (a TF2 population file) and says what it holds: each wave's robots, bosses, Tanks and money, the spawn names it sends robots to, its #base files and whether a server would find them, and the robot templates it names. problems stop the mission from running; notes say what to know before it goes on a normal map (other spawn names, Tanks).",
	name: "mission_survey",
	params: [MISSION_PARAM, ROOT_PARAM],
	run: async (args) => {
		const found = locate(args, text(args, "mission"));
		return { ...surveyMission(found.path, rootOf(args)), source: found.source };
	},
	summary: "Say what a mission file holds and what is wrong with it",
	writes: false,
};

/**
 * Puts a mission file in place all at once (tools/atomic-write.ts). Without
 * overwrite it is created only when the name is free, checked and created in
 * one step: of two calls at once, or a call and its retry, one writes and the
 * other is told the file is there, never replacing it.
 */
async function placeMission(target: string, content: string | Uint8Array, overwrite: boolean): Promise<void> {
	try {
		await writeFileAtomic(target, content, { exclusive: !overwrite });
	} catch (error) {
		if ((error as NodeJS.ErrnoException).code === "EEXIST") {
			throw new ToolError(`${target} is there already: pass overwrite to replace it, or name to add it under another name`);
		}
		throw error;
	}
}

/** Copies the #base files a mission still misses into the folder, from the places they can come from. Returns the files written. */
async function bringBases(target: string, root: string, from: readonly string[]): Promise<string[]> {
	const written: string[] = [];
	const population = join(root, POPULATION_DIR);
	for (let round = 0; round < 8; round++) {
		const missing = findMissingBases(basename(target), shippedFolders(root)).missing;
		const copyable = missing.map((base) => ({ base, folder: from.find((folder) => existsSync(join(folder, base))) })).filter((entry) => entry.folder !== undefined);
		if (copyable.length === 0) break;
		for (const { base, folder } of copyable) {
			// A base another call put there in between is kept, not replaced.
			await writeFileAtomic(join(population, base), await readFile(join(folder as string, base)), { exclusive: true }).catch((error: NodeJS.ErrnoException) => {
				if (error.code !== "EEXIST") throw error;
			});
			written.push(join(population, base));
		}
	}
	return written;
}

type Written = MissionSurvey & { written: string[] };

const missionAdd: Operation = {
	command: ["mission", "add"],
	description:
		"Brings a mission into a folder's scripts/population: a .pop file from anywhere, or one of the original AOT templates by name. name gives it a new name, which a file with other characters than letters, digits, _ and - needs. Its #base files that neither the folder nor AOT has are copied with it when they sit next to the source. Then list it in a map's file with map_add_mission, as <template> or <map>_<template>.",
	name: "mission_add",
	params: [
		{ ...MISSION_PARAM, description: "The .pop file's path, or the name of an original AOT template.", name: "source" },
		{ description: "The name it gets, without .pop. Default: the source file's name.", name: "name", type: "string" },
		{ description: "Replace a mission of that name the folder already has.", name: "overwrite", type: "boolean" },
		ROOT_PARAM,
	],
	run: async (args): Promise<Written> => {
		const root = rootOf(args);
		const found = locate(args, text(args, "source"));
		const name = text(args, "name") || nameOf(found.path);
		const problem = missionNameProblem(name);
		if (problem) {
			throw new ToolError(`${problem}: give it another name with name (--name <name>)`);
		}
		const target = join(root, POPULATION_DIR, `${name}.pop`);
		if (existsSync(target) && !flag(args, "overwrite")) {
			throw new ToolError(`${target} is there already: pass overwrite to replace it, or name to add it under another name`);
		}
		if (found.path !== target) await placeMission(target, await readFile(found.path), flag(args, "overwrite"));
		const written = [target, ...(await bringBases(target, root, [dirname(found.path), join(repoRoot, ORIGINALS_DIR)]))];
		return { ...surveyMission(target, root), written };
	},
	summary: "Bring a mission file into a folder",
	writes: true,
};

const missionWrite: Operation = {
	command: ["mission", "write"],
	description:
		"Writes a new mission to a folder's scripts/population/<name>.pop from its text (TF2's population file format: #base lines, then a WaveSchedule block with Wave blocks). The text is read first, and nothing is written when it has a problem: unbalanced braces, no Wave, a #base file a server would not find, a robot template nobody defines, a wave that can never end. Name a shared template <tier>_<name> (norm, int, adv, exp) and a mission made for one map <map>_<tier>_<name>.",
	name: "mission_write",
	params: [
		{ description: "The mission's name, without .pop: letters, digits, _ and - only.", name: "name", positional: true, required: true, type: "string" },
		{ description: "The population file's text.", name: "text", type: "string" },
		{ description: "A file to take the text from, instead of text.", name: "file", type: "string" },
		{ description: "Replace a mission of that name the folder already has.", name: "overwrite", type: "boolean" },
		ROOT_PARAM,
	],
	run: async (args): Promise<Written> => {
		const root = rootOf(args);
		const name = text(args, "name");
		const problem = missionNameProblem(name);
		if (problem) throw new ToolError(problem);
		if ((args.text === undefined) === (args.file === undefined)) {
			throw new ToolError("give the mission's text in exactly one of text and file (--file <path>)");
		}
		if (args.file !== undefined && !existsSync(text(args, "file"))) {
			throw new ToolError(`${text(args, "file")} is not there`);
		}
		const content = args.file !== undefined ? await readFile(text(args, "file"), "utf8") : text(args, "text");
		const target = join(root, POPULATION_DIR, `${name}.pop`);
		if (existsSync(target) && !flag(args, "overwrite")) {
			throw new ToolError(`${target} is there already: pass overwrite to replace it`);
		}
		// Read from a folder of its own first, so a mission with a problem never lands in scripts/population.
		const trial = await mkdtemp(join(tmpdir(), "aot-mission-"));
		try {
			await writeFile(join(trial, `${name}.pop`), content);
			const survey = surveyMission(join(trial, `${name}.pop`), root);
			if (survey.problems.length > 0) {
				throw new ToolError(`the mission was not written, it has ${survey.problems.length === 1 ? "a problem" : "problems"}:\n- ${survey.problems.join("\n- ")}`);
			}
		} finally {
			await rm(trial, { force: true, recursive: true });
		}
		await placeMission(target, content, flag(args, "overwrite"));
		return { ...surveyMission(target, root), written: [target] };
	},
	summary: "Write a new mission file from its text",
	writes: true,
};

export const missionOperations: readonly Operation[] = [missionsList, missionSurvey, missionAdd, missionWrite];
