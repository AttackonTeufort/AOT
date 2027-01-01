// Reads a mission (a TF2 population file) and says what it holds and what
// would stop it from running on an AOT server: its waves, its money, the
// spawn names it sends robots to, its Tanks, its #base files and the robot
// templates it names. Nothing is run; the file is only read.
//
// Used by the agent tools (tools/agent/) and the site's data
// (site/scripts/missions.ts).

import { existsSync, readFileSync } from "node:fs";
import { basename, dirname, isAbsolute, join, resolve } from "node:path";

import { repoRoot, STOCK_TEMPLATES } from "./aot-files";
import { INI_LIMITS } from "./map-files";
import { block, blocks, get, isPlainBaseName, keyProblems, type Kv, loadPopfile, lower, popfileBaseNames, popfileBasePaths, str, tokenize } from "./popfile-kv";
import { countWave, isSupport, spawnLocks, totalCount, waitProblems, type WaveCount } from "./popfile-waves";

/** The end of each problem that keeps a wave from ending. */
export const NEVER_ENDS = " (the wave never ends)";
/** Where missions are, under a server's tf/ folder (and under the repo). */
export const POPULATION_DIR = "scripts/population";
/** AOT templates the repo keeps that cannot run as they are (they #base robot files nobody has); not part of the release. */
export const ORIGINALS_DIR = "assets/_popfiles/popfiles";
/** The repo's copies of the robot templates TF2 ships inside its own files. */
const STOCK_COPIES_DIR = "assets/_popfiles/popfiles/_tank";
/** How deep #base files may nest (include/aot_popfiles.inc AOT_POPFILE_BASE_DEPTH). */
const BASE_DEPTH = 4;

const SAFE_MISSION = /^[A-Za-z0-9_-]+$/;
const TIERS = new Set(["adv", "exp", "int", "norm"]);
/** "Where" values that are not the name of a spawn point. */
const NOT_A_SPAWN = new Set(["ahead", "anywhere", "behind"]);

/**
 * The folders a mission's file and #base files are read from, for a folder
 * laid out like tf/: its own missions, the ones AOT ships, the repo's copies
 * of TF2's own robot templates, then the AOT templates kept out of the release.
 */
export function templateFolders(root: string): string[] {
	return [...new Set([join(root, POPULATION_DIR), join(repoRoot, POPULATION_DIR), join(repoRoot, STOCK_COPIES_DIR), join(repoRoot, ORIGINALS_DIR)])];
}

/** The folders a server would find a mission's files in: the folder's own and the ones AOT ships. */
export function shippedFolders(root: string): string[] {
	return [...new Set([join(root, POPULATION_DIR), join(repoRoot, POPULATION_DIR)])];
}

/** Why a name cannot be a mission's name; "" when it can. */
export function missionNameProblem(name: string): string {
	if (!SAFE_MISSION.test(name)) {
		return `mission name "${name}" may only have letters, digits, _ and -`;
	}
	return name.length > INI_LIMITS.mission ? `mission name ${name} is longer than ${INI_LIMITS.mission} characters` : "";
}

/** "cp_badlands_adv_machine_massacre" on cp_badlands is "Machine Massacre", tier "adv". mapId "" for a shared template. */
export function missionLabel(mapId: string, popfile: string): { label: string; tier: string } {
	const rest = mapId !== "" && popfile.startsWith(`${mapId}_`) ? popfile.slice(mapId.length + 1) : popfile;
	const [first = "", ...words] = rest.split("_");
	const tier = TIERS.has(first) ? first : "";
	const named = tier ? words : [first, ...words];
	const label = named
		.filter(Boolean)
		.map((word) => (word[0] ?? "").toUpperCase() + word.slice(1))
		.join(" ");
	return { label, tier };
}

export type WaveSurvey = WaveCount & {
	/** The wave, from 1. */
	number: number;
	/** Money the wave's robots drop (the TotalCurrency of its WaveSpawns). */
	currency: number;
	/** Spawn names the wave sends robots to. */
	spawnNames: string[];
	/** WaveSpawns that keep sending robots until the wave ends. */
	support: number;
	/** Tanks, which are counted in bosses too. */
	tanks: number;
	/** Every robot the wave sends, bosses too but not Tanks; a Support WaveSpawn counts its TotalCount once. */
	sent: number;
};

export type MissionSurvey = {
	/** The #base files the file names itself. */
	bases: string[];
	/** #base files that are not installed yet but sit next to the file, so mission_add can copy them along. */
	basesBeside: string[];
	file: string;
	/** "mission": it has waves; "robot templates": it only defines robots for other files to name with #base. */
	kind: "mission" | "robot templates";
	label: string;
	/** #base files, through its #base files, that are nowhere: not installed and not next to the file. */
	missingBases: string[];
	/** The file's name without ".pop": the name a map file lists it by. */
	name: string;
	/** What to know before the mission goes on a normal map. */
	notes: string[];
	/** What stops the mission from running, one line of text each. */
	problems: string[];
	/** Every spawn name the file and its #base files send robots to. */
	spawnNames: string[];
	startingCurrency: number;
	/** Robots sent outside the waves: Sentry Busters, Snipers, Spies, Engineers. */
	supportMissions: { beginAtWave: number; objective: string; where: string[] }[];
	/** Path nodes the mission starts its Tanks at (StartingPathTrackNode). */
	tankStartNodes: string[];
	tier: string;
	/** Starting money and what every wave drops. */
	totalCurrency: number;
	waves: WaveSurvey[];
};

const number = (value: string | undefined) => {
	const parsed = Number(value ?? 0);
	return Number.isFinite(parsed) ? parsed : 0;
};

/** The spawn names a block sends robots to, itself and the blocks inside it. */
function spawnNamesIn(kv: Kv, found = new Set<string>()): Set<string> {
	for (const [key, value] of kv) {
		const body = block(value);
		if (body) {
			spawnNamesIn(body, found);
		} else if ((lower(key) === "where" || lower(key) === "closestpoint") && typeof value === "string" && value !== "" && !NOT_A_SPAWN.has(lower(value))) {
			found.add(value);
		}
	}
	return found;
}

/**
 * Every spawn name a file and its #base files send robots to, read line by
 * line as the plugin does (AOT_CollectSpawnNames in include/aot_popfiles.inc),
 * so the answer is the list of spawn points AOT makes for the mission.
 */
function collectSpawnNames(file: string, folders: readonly string[], found = new Set<string>(), depth = 0): Set<string> {
	const name = lower(file).endsWith(".pop") ? file : `${file}.pop`;
	const folder = folders.find((candidate) => existsSync(join(candidate, name)));
	if (folder === undefined) return found;
	for (const raw of readFileSync(join(folder, name), "utf8").split(/\r?\n/)) {
		const line = raw.replace(/\/\/.*$/, "").trim();
		const base = /^#base\s+"?([^"]+?)"?$/i.exec(line)?.[1];
		if (base !== undefined) {
			if (depth < BASE_DEPTH && isPlainBaseName(base)) collectSpawnNames(base.trim(), folders, found, depth + 1);
			continue;
		}
		const where = /^"?(?:Where|ClosestPoint)"?\s+"?([^"\s]+)"?/i.exec(line)?.[1];
		if (where !== undefined && !NOT_A_SPAWN.has(lower(where))) found.add(where);
	}
	return found;
}

/** Every value of a key anywhere inside a block. */
function valuesOf(kv: Kv, key: string, found: string[] = []): string[] {
	for (const [name, value] of kv) {
		const body = block(value);
		if (body) {
			valuesOf(body, key, found);
		} else if (lower(name) === lower(key) && typeof value === "string") {
			found.push(value);
		}
	}
	return found;
}

/** How many Tanks a WaveSpawn sends. */
function tanksOf(waveSpawn: Kv): number {
	const has = (kv: Kv): boolean => kv.some(([key, value]) => Array.isArray(value) && (lower(key) === "tank" || has(value)));
	return has(waveSpawn) ? Math.max(1, totalCount(waveSpawn)) : 0;
}

function surveyWave(wave: Kv, index: number, templates: Map<string, Kv>): WaveSurvey {
	const spawns = blocks(wave, "WaveSpawn");
	return {
		...countWave(wave, templates),
		currency: spawns.reduce((sum, spawn) => sum + number(str(get(spawn, "TotalCurrency"))), 0),
		number: index + 1,
		sent: spawns.reduce((sum, spawn) => sum + (tanksOf(spawn) > 0 ? 0 : totalCount(spawn)), 0),
		spawnNames: [...spawnNamesIn(wave)].sort(),
		support: spawns.filter(isSupport).length,
		tanks: spawns.reduce((sum, spawn) => sum + (isSupport(spawn) ? 0 : tanksOf(spawn)), 0),
	};
}

/** What to say of a #base with a folder in its name. */
export const basePathProblem = (base: string) =>
	`#base ${base} names a folder: AOT's tools do not read it, and AOT refuses the mission when a server lacks it. Put the file next to the mission in ${POPULATION_DIR} and name it without the folder`;

/**
 * The #base files a file needs, through its #base files, that are in none of
 * the folders, and whether they nest too deep. paths are the ones with a
 * folder in their name, which are never looked up or copied.
 */
export function findMissingBases(file: string, folders: readonly string[], depth = 0, seen = new Set<string>()): { missing: string[]; paths: string[]; tooDeep: boolean } {
	const name = lower(file).endsWith(".pop") ? file : `${file}.pop`;
	if (seen.has(lower(name))) {
		return { missing: [], paths: [], tooDeep: false };
	}
	seen.add(lower(name));
	const folder = folders.find((candidate) => existsSync(join(candidate, name)));
	if (folder === undefined) {
		return { missing: STOCK_TEMPLATES.has(lower(name)) ? [] : [name], paths: [], tooDeep: false };
	}
	const text = readFileSync(join(folder, name), "utf8");
	const result = { missing: [] as string[], paths: popfileBasePaths(text), tooDeep: false };
	for (const base of popfileBaseNames(text)) {
		if (depth >= BASE_DEPTH) {
			result.tooDeep = true;
			continue;
		}
		const inner = findMissingBases(base, folders, depth + 1, seen);
		result.missing.push(...inner.missing);
		result.paths.push(...inner.paths);
		result.tooDeep ||= inner.tooDeep;
	}
	return result;
}

/** What is wrong with a population file's text before anything else is read: its braces. */
function shapeProblems(text: string): string[] {
	let depth = 0;
	for (const token of tokenize(text.replaceAll(/^\s*#base.*$/gim, ""))) {
		depth += token === "{" ? 1 : token === "}" ? -1 : 0;
		if (depth < 0) {
			return ["the file closes a block it never opened: one } too many"];
		}
	}
	return depth > 0 ? [`the file leaves ${depth} ${depth === 1 ? "block" : "blocks"} open: } is missing`] : [];
}

/**
 * Reads a mission file. root is the folder laid out like tf/ the mission is
 * for (a map pack, a server's tf/ or this checkout): its own missions come
 * first when #base files are looked for.
 */
export function surveyMission(file: string, root: string = repoRoot): MissionSurvey {
	const path = resolve(file);
	const text = readFileSync(path, "utf8");
	const name = basename(path).replace(/\.pop$/i, "");
	const folders = [...new Set([dirname(path), ...templateFolders(root)])];
	const templates = new Map<string, Kv>();
	const unread = new Set<string>();
	const { schedule } = loadPopfile(folders, basename(path), templates, unread);
	const waves = blocks(schedule, "Wave").map((wave, index) => surveyWave(wave, index, templates));
	const supportMissions = blocks(schedule, "Mission").map((mission) => ({
		beginAtWave: number(str(get(mission, "BeginAtWave"))) || 1,
		objective: str(get(mission, "Objective")) ?? "",
		where: [...spawnNamesIn(mission)].sort(),
	}));
	const startingCurrency = number(str(get(schedule, "StartingCurrency")));
	const here = dirname(path);
	const installed = shippedFolders(root);
	const { missing, paths, tooDeep } = findMissingBases(basename(path), [...new Set([here, ...installed])]);
	// A file outside scripts/population can lean on #base files next to it that no server has yet.
	const notInstalled = installed.some((folder) => resolve(folder) === here) ? missing : [...new Set(popfileBaseNames(text).flatMap((base) => findMissingBases(base, installed).missing))];
	const basesBeside = notInstalled.filter((base) => !missing.includes(base));
	const spawnNames = [...collectSpawnNames(basename(path), folders)].sort();
	const templatesOnly = waves.length === 0 && block(get(schedule, "Templates")) !== undefined;
	const tankStartNodes = [...new Set(valuesOf(schedule, "StartingPathTrackNode"))].sort();
	const used = new Set(valuesOf(schedule, "Template").map(lower));
	const undefinedTemplates = unread.size > 0 ? [] : [...used].filter((template) => !templates.has(template)).sort();

	const problems = [...shapeProblems(text), ...keyProblems(text), ...paths.map(basePathProblem)];
	const nameProblem = missionNameProblem(name);
	if (nameProblem) problems.push(nameProblem);
	if (waves.length === 0 && !templatesOnly) problems.push("the file has neither a Wave block nor a Templates block: TF2 has nothing to run");
	for (const base of missing) {
		problems.push(`#base ${base} is neither in ${POPULATION_DIR} nor in TF2: TF2 crashes the server at the next round start, so AOT refuses the mission`);
	}
	if (tooDeep) problems.push(`#base files nest deeper than ${BASE_DEPTH} levels, which AOT counts as broken`);
	for (const template of undefinedTemplates) {
		problems.push(`robot template ${template} is defined in neither the file nor its #base files`);
	}
	problems.push(...[...waitProblems(schedule), ...spawnLocks(schedule)].map((problem) => `${problem}${NEVER_ENDS}`));

	const notes: string[] = [];
	if (basesBeside.length > 0) {
		notes.push(`#base ${basesBeside.join(", ")} is not installed: it sits next to the file, and mission_add copies it along`);
	}
	const others = spawnNames.filter((spawn) => spawn !== "spawnbot");
	if (others.length > 0) {
		notes.push(`sends robots to ${others.join(", ")}: on a normal map each of those names gets a copy of the spawnbot points, unless the map's file places it by hand under [spawns]`);
	}
	const tanks = waves.reduce((sum, wave) => sum + wave.tanks, 0);
	if (tanks > 0) {
		notes.push(`sends ${tanks} ${tanks === 1 ? "Tank" : "Tanks"} (waves ${waves.filter((wave) => wave.tanks > 0).map((wave) => wave.number).join(", ")}): a Tank needs a route, the payload track or one AOT builds over the navigation mesh; sm_aot_tank_route shows it on the map, and a map with no route plays the wave without the Tank`);
	}
	return {
		bases: popfileBaseNames(text),
		basesBeside,
		file: path,
		kind: templatesOnly ? "robot templates" : "mission",
		...missionLabel("", name),
		missingBases: missing,
		name,
		notes,
		problems,
		spawnNames,
		startingCurrency,
		supportMissions,
		tankStartNodes,
		totalCurrency: startingCurrency + waves.reduce((sum, wave) => sum + wave.currency, 0),
		waves,
	};
}

export type MissionSource = "folder" | "aot" | "originals" | "file";

/**
 * Finds a mission by name or by path: a .pop file as given, then the
 * folder's own missions, the ones AOT ships, and the AOT templates kept out of the release.
 * Null when it is in none of them.
 */
export function findMission(nameOrPath: string, root: string = repoRoot): { path: string; source: MissionSource } | null {
	if (/[\\/]/.test(nameOrPath) || isAbsolute(nameOrPath)) {
		return existsSync(nameOrPath) ? { path: resolve(nameOrPath), source: "file" } : null;
	}
	const file = lower(nameOrPath).endsWith(".pop") ? nameOrPath : `${nameOrPath}.pop`;
	const places: [string, MissionSource][] = [
		[join(root, POPULATION_DIR), "folder"],
		[join(repoRoot, POPULATION_DIR), "aot"],
		[join(repoRoot, ORIGINALS_DIR), "originals"],
	];
	for (const [folder, source] of places) {
		if (existsSync(join(folder, file))) {
			return { path: join(folder, file), source };
		}
	}
	return null;
}
