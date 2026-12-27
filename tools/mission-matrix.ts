// Every mission of the catalogue on every supported map, checked without a
// server: will the mission load and play there? The rules are the ones that
// stop a mission in the game:
//
// - the map can be AOT at all (not an mvm_ map, not a menu or training map,
//   and with the .bsp read: it has somewhere for the robots to come from);
// - a mission made for one map is offered on that map only (not a failure
//   elsewhere: "n/a");
// - its file and every #base file are there (AOT refuses it otherwise, as TF2
//   would crash), it has waves, and as many as the catalogue says;
// - TF2 can read the whole file: no key without a value (TF2 stops there and
//   loses the waves after it);
// - every WaitForAllDead / WaitForAllSpawned names a group that can end, or
//   that wave never ends;
// - every group of robots fits under its MaxActive and the server's robot
//   limit, or it never comes and that wave never ends;
// - the spawn names it sends robots to come with the map, or fit in the
//   map's spare spawn points (spawn_catalog.inc, spawn_spare.inc); TF2
//   rejects the whole file for one unknown name ("Invalid Where argument");
// - Tanks run only on payload maps with a track; anywhere else AOT removes
//   each Tank as it spawns and the wave goes on (a note, not a failure),
//   unless every wave is Tanks only and nothing would be left to play.
//
//   bun tools/mission-matrix.ts [--catalogue <missions.cfg>] [--maps <file or a,b,c>]
//       [--tf-maps <tf/maps folder>] [--out <csv>]
//
// --maps     default: the maps AOT supports, site/src/data/vanilla-maps.json
//            and workshop-maps.json.
// --tf-maps  also read each map's .bsp: whether a payload map has a track for
//            the Tank and whether the robots have anywhere to spawn. Slow;
//            CI runs without it.
// --out      the CSV of every pair (mission, map, result, reason, notes);
//            default dist/mission-matrix.csv.
//
// Exit code 1 when a pair fails or the catalogue has a problem. With no
// catalogue yet the check is skipped. What only a server shows (TF2 takes the
// file, the waves it counts) is the sweep: bun tools/host-check.ts --sweep.

import { existsSync, readdirSync, readFileSync } from "node:fs";
import { mkdir, writeFile } from "node:fs/promises";
import { dirname, join, relative, resolve } from "node:path";

import { repoRoot } from "./aot-files";
import { readBsp } from "./bsp";
import { missionPopfile, readMapFiles } from "./map-files";
import { CATALOGUE_FILE, type CatalogueMission, isOffered, readCatalogue } from "./mission-list";
import { missionNameProblem, POPULATION_DIR, shippedFolders, surveyMission, templateFolders } from "./mission-survey";
import { mapKind, type MapSurvey, surveyBsp } from "./map-survey";
import { keyProblems, loadPopfile } from "./popfile-kv";
import { missingFiles } from "./popfile-files";
import { spawnLocks, waitIssues } from "./popfile-waves";
import { WORKSHOP_LIST } from "./workshop-list";

/** Spawn names AOT gives every map besides "spawnbot" (spawn_catalog.inc g_AotCommonSpawnNames). */
export const COMMON_SPAWN_NAMES = new Set(
	["spawnbot_giant", "spawnbot_chief", "spawnbot_mission_spy", "spawnbot_mission_sniper", "spawnbot_mission_engineer", "spawnbot_mission_sentry_buster", "spawnbot_mission_sentrybuster", "flankers", "behind"].map((name) => name.toLowerCase())
);
/** Names of the server's missions a map gets at load (spawn_catalog.inc AOT_MAX_CATALOG_NAMES). */
const CATALOG_NAMES = 32;
/** Names a mission loaded later may still add (spawn_spare.inc AOT_SPARE_SLOTS). */
const SPARE_SLOTS = 8;

export type MatrixMap = {
	map: string;
	kind: MapSurvey["kind"];
	/** A payload map: the Tank follows the cart's track. */
	payload: boolean;
	/** From the .bsp: the payload track the Tank needs is there; null when the .bsp was not read. */
	route: boolean | null;
	/** From the .bsp: where the robots come from; null when the .bsp was not read. */
	spawns: "map" | "blu" | "none" | null;
	/** Spawn names the map's file places by hand, in lower case. */
	placed: Set<string>;
};

export type MissionCheck = {
	mission: CatalogueMission;
	/** What stops the mission on every map, one line each. */
	problems: string[];
	/** Waves that send Tanks and nothing else, from 1. */
	tankOnlyWaves: number[];
	/** Spawn names besides "spawnbot", in lower case; null when the file is not read (TF2's own). */
	spawnNames: string[] | null;
	/** What is odd but harmless on every map, one line each (a WaveSpawn that starts without waiting). */
	notes?: string[];
};

export type Cell = { mission: string; map: string; result: "pass" | "fail" | "n/a"; reason: string; notes: string };

const PAYLOAD_MODES = new Set(["Payload", "Payload Race"]);

/** The maps AOT supports: TF2's own (site list) and the Workshop maps on AOT's list. */
export function supportedMaps(root: string = repoRoot): { map: string; payload: boolean }[] {
	const builtIn = JSON.parse(readFileSync(join(root, "site/src/data/vanilla-maps.json"), "utf8")) as { map: string; modes: string[] }[];
	const workshop = JSON.parse(readFileSync(join(root, WORKSHOP_LIST), "utf8")) as { map: string }[];
	return [
		...builtIn.map((entry) => ({ map: entry.map, payload: entry.modes.some((mode) => PAYLOAD_MODES.has(mode)) })),
		// A Workshop map's mode is its prefix (tools/workshop-list.ts).
		...workshop.map((entry) => ({ map: entry.map, payload: /^plr?_/.test(entry.map) })),
	];
}

/** The spawn names a population file's own lines send robots to, read as AOT reads them for its catalogue. */
export function spawnNamesIn(text: string): string[] {
	const names = new Set<string>();
	for (const raw of text.split(/\r?\n/)) {
		const name = /^\s*"?(?:Where|ClosestPoint)"?\s+"?([^"\s]+)"?/i.exec(raw.replace(/\/\/.*$/, ""))?.[1]?.toLowerCase();
		if (name !== undefined && !["ahead", "anywhere", "behind"].includes(name)) names.add(name);
	}
	return [...names];
}

/**
 * The spawn names every AOT map gets at load: the common ones and those of
 * every mission file AOT ships, when they fit in the limit; otherwise only
 * the common ones are sure, as the plugin picks the rest in no set order.
 */
export function loadTimeSpawnNames(root: string = repoRoot): Set<string> {
	const folder = join(root, POPULATION_DIR);
	const names = new Set(COMMON_SPAWN_NAMES);
	const files = existsSync(folder) ? readdirSync(folder).filter((name) => /\.pop$/i.test(name) && !/^(?:mvm|robot)_/i.test(name)) : [];
	for (const file of files) {
		for (const name of spawnNamesIn(readFileSync(join(folder, file), "utf8"))) names.add(name);
	}
	names.delete("spawnbot");
	return names.size <= CATALOG_NAMES ? names : new Set(COMMON_SPAWN_NAMES);
}

/** What stops a catalogue mission everywhere, read once per mission. */
export function checkMission(mission: CatalogueMission, root: string = repoRoot): MissionCheck {
	const check: MissionCheck = { mission, problems: [], spawnNames: null, tankOnlyWaves: [] };
	const nameProblem = missionNameProblem(mission.name);
	if (nameProblem) check.problems.push(nameProblem);
	if (mission.waves <= 0) check.problems.push("the catalogue gives it no waves");
	if (mission.source === "tf2") return check;
	if (mission.source !== "aot") {
		check.problems.push(`source "${mission.source}" is neither aot nor tf2`);
		return check;
	}
	const folders = shippedFolders(root);
	const file = missionPopfile(mission.map, mission.name, folders);
	if (file === null) {
		check.problems.push(`no file: ${POPULATION_DIR}/${mission.name}.pop is not shipped`);
		return check;
	}
	const folder = folders.find((candidate) => existsSync(join(candidate, file))) as string;
	const survey = surveyMission(join(folder, file), root);
	check.problems.push(...survey.problems);
	// TF2 stops reading at a key with no value and drops the waves after it.
	check.problems.push(...keyProblems(readFileSync(join(folder, file), "utf8")).map((problem) => `${file} ${problem}`));
	if (survey.kind === "robot templates") check.problems.push(`${file} only defines robots: it has no Wave block to play`);
	else if (survey.waves.length !== mission.waves) {
		check.problems.push(`the catalogue says ${mission.waves} waves, ${file} has ${survey.waves.length}: the catalogue is out of date`);
	}
	// Read as surveyMission reads it, so a #base file that is only a template still counts.
	const { schedule } = loadPopfile([folder, ...templateFolders(root)], file, new Map(), new Set());
	const waits = waitIssues(schedule);
	check.problems.push(...[...waits.locks, ...spawnLocks(schedule)].map((problem) => `${problem} (the wave never ends)`));
	const missing = missingFiles(readFileSync(join(folder, file), "utf8"));
	check.notes = missing.map((name) => `names ${name}, which TF2 does not have`);
	if (waits.notes.length > 0) check.notes.push(`${waits.notes.length} wait${waits.notes.length === 1 ? "" : "s"} TF2 skips, so a group starts early`);
	check.tankOnlyWaves = survey.waves.filter((wave) => wave.tanks > 0 && wave.robots === 0 && wave.bosses <= wave.tanks).map((wave) => wave.number);
	check.spawnNames = survey.spawnNames.map((name) => name.toLowerCase()).filter((name) => name !== "spawnbot");
	return check;
}

/** One mission on one map. loadNames: the spawn names every map gets at load (loadTimeSpawnNames). */
export function checkPair(check: MissionCheck, map: MatrixMap, loadNames: ReadonlySet<string>): Cell {
	const { mission } = check;
	const waves = mission.waves;
	const cell = (result: Cell["result"], reason: string, notes: string[] = []): Cell => ({ map: map.map, mission: mission.name, notes: notes.join("; "), reason, result });
	if (!isOffered(mission, map.map)) return cell("n/a", `made for ${mission.map}`);
	if (map.kind === "mvm") return cell("fail", "an mvm_ map is Mann vs. Machine already: AOT never runs there");
	if (map.kind === "unplayable") return cell("fail", "nobody plays a match on this map: AOT leaves it alone");
	if (map.spawns === "none") return cell("fail", "the map has no spawnbot and no BLU spawn point: the robots have nowhere to come from");
	if (check.problems.length > 0) return cell("fail", check.problems.join("; "));
	const missing = (check.spawnNames ?? []).filter((name) => !loadNames.has(name) && !map.placed.has(name));
	if (missing.length > SPARE_SLOTS) {
		return cell("fail", `sends robots to ${missing.length} spawn names the map does not get at load, more than its ${SPARE_SLOTS} spare points: ${missing.join(", ")}`);
	}
	const notes: string[] = [...(check.notes ?? [])];
	if (missing.length > 0) notes.push(`${missing.length} spawn names from spare points (${missing.join(", ")})`);
	const tanksGo = !map.payload || map.route === false;
	if (mission.tanks > 0 && tanksGo) {
		if (waves > 0 && check.tankOnlyWaves.length >= waves) return cell("fail", "every wave sends only Tanks, and this map has no payload track for them: nothing would be left to play");
		notes.push(`${mission.tanks} Tanks removed (${map.payload ? "the payload track was not found" : "not a payload map"})`);
		if (check.tankOnlyWaves.length > 0) notes.push(`wave ${check.tankOnlyWaves.join(", ")} sends only Tanks and ends at once here`);
	}
	if (mission.source === "tf2") notes.push("TF2's own file: read in the game only (host-check --sweep)");
	return cell("pass", "", notes);
}

/** The supported maps with what the matrix needs of them; the .bsp read when a maps folder is given. */
export async function matrixMaps(names: readonly { map: string; payload: boolean }[], tfMaps: string): Promise<MatrixMap[]> {
	const files = new Map((await readMapFiles(repoRoot)).map((file) => [file.map, file]));
	const maps: MatrixMap[] = [];
	for (const { map, payload } of names) {
		const file = files.get(map) ?? null;
		const entry: MatrixMap = { kind: mapKind(map), map, payload, placed: new Set((file?.spawns ?? []).map((spawn) => spawn.name.toLowerCase())), route: null, spawns: null };
		const bsp = tfMaps ? join(tfMaps, `${map}.bsp`) : "";
		if (bsp && existsSync(bsp)) {
			const survey = surveyBsp(map, await readBsp(bsp), file);
			entry.payload = survey.payload.carts > 0;
			entry.route = survey.payload.carts > 0 && survey.payload.trackNodes > 1;
			entry.spawns = survey.robotSpawns.source;
		}
		maps.push(entry);
	}
	return maps;
}

/** What is wrong with the catalogue as a whole: names twice, a map nobody supports. */
export function catalogueProblems(missions: readonly CatalogueMission[], maps: readonly string[]): string[] {
	const problems: string[] = [];
	const seen = new Set<string>();
	const known = new Set(maps);
	for (const mission of missions) {
		if (seen.has(mission.name.toLowerCase())) problems.push(`${mission.name} is in the catalogue twice`);
		seen.add(mission.name.toLowerCase());
		if (mission.map !== "" && !known.has(mission.map)) problems.push(`${mission.name} is made for ${mission.map}, which is not a supported map: it is offered nowhere`);
	}
	return problems;
}

const csvField = (text: string) => (/[",\r\n]/.test(text) ? `"${text.replaceAll('"', '""')}"` : text);

export function matrixCsv(cells: readonly Cell[]): string {
	const rows = cells.map((cell) => [cell.mission, cell.map, cell.result, cell.reason, cell.notes].map(csvField).join(","));
	return `mission,map,result,reason,notes\n${rows.join("\n")}\n`;
}

/** The checked pairs, counted: what CI and the sweep plan print. */
export function matrixSummary(cells: readonly Cell[]): string[] {
	const count = (result: Cell["result"]) => cells.filter((cell) => cell.result === result).length;
	const noted = cells.filter((cell) => cell.result === "pass" && cell.notes !== "").length;
	const lines = [`${count("pass") + count("fail")} pairs offered: ${count("pass")} pass (${noted} with notes), ${count("fail")} fail; ${count("n/a")} not offered (missions made for one map)`];
	const byReason = new Map<string, { maps: Set<string>; missions: Set<string> }>();
	for (const cell of cells.filter((entry) => entry.result === "fail")) {
		const group = byReason.get(cell.reason) ?? { maps: new Set(), missions: new Set() };
		group.maps.add(cell.map);
		group.missions.add(cell.mission);
		byReason.set(cell.reason, group);
	}
	const shown = (items: Set<string>) => `${[...items].slice(0, 6).join(", ")}${items.size > 6 ? `, +${items.size - 6}` : ""}`;
	for (const [reason, group] of [...byReason].sort((a, b) => b[1].maps.size * b[1].missions.size - a[1].maps.size * a[1].missions.size).slice(0, 25)) {
		lines.push(`FAIL  ${group.missions.size} missions x ${group.maps.size} maps: ${reason} [missions ${shown(group.missions)}; maps ${shown(group.maps)}]`);
	}
	return lines;
}

function readArgs(argv: readonly string[]) {
	const options = { catalogue: join(repoRoot, CATALOGUE_FILE), maps: "", out: join(repoRoot, "dist/mission-matrix.csv"), tfMaps: "" };
	for (let index = 0; index < argv.length; index++) {
		const name = argv[index];
		const value = argv[++index];
		if (value === undefined) throw new Error(`${name} needs a value`);
		if (name === "--catalogue") options.catalogue = resolve(value);
		else if (name === "--maps") options.maps = value;
		else if (name === "--tf-maps") options.tfMaps = resolve(value);
		else if (name === "--out") options.out = resolve(value);
		else throw new Error(`unknown option ${name}`);
	}
	return options;
}

/** --maps: a file of map names (all.txt) or a comma list, each with its payload mode from the site's lists. */
function chosenMaps(given: string): { map: string; payload: boolean }[] {
	const all = supportedMaps();
	if (!given) return all;
	const names = (existsSync(given) ? readFileSync(given, "utf8") : given).split(/[\s,]+/).filter(Boolean);
	const known = new Map(all.map((entry) => [entry.map, entry.payload]));
	return names.map((map) => ({ map, payload: known.get(map) ?? /^plr?_/.test(map) }));
}

async function main() {
	const options = readArgs(process.argv.slice(2));
	const missions = readCatalogue(options.catalogue);
	if (missions === null) {
		console.log(`mission matrix: no catalogue yet (${relative(repoRoot, options.catalogue)}), skipped`);
		return;
	}
	const maps = await matrixMaps(chosenMaps(options.maps), options.tfMaps);
	const loadNames = loadTimeSpawnNames();
	const checks = missions.map((mission) => checkMission(mission));
	const cells: Cell[] = [];
	for (const check of checks) {
		for (const map of maps) cells.push(checkPair(check, map, loadNames));
	}
	await mkdir(dirname(options.out), { recursive: true });
	await writeFile(options.out, matrixCsv(cells));
	const problems = catalogueProblems(missions, supportedMaps().map((entry) => entry.map));
	console.log(`mission matrix: ${missions.length} missions x ${maps.length} maps${options.tfMaps ? " (.bsp read)" : ""}, written to ${relative(process.cwd(), options.out)}`);
	for (const line of [...matrixSummary(cells), ...problems.map((problem) => `FAIL  catalogue: ${problem}`)]) console.log(line);
	if (problems.length > 0 || cells.some((cell) => cell.result === "fail")) process.exitCode = 1;
}

if (import.meta.main) {
	try {
		await main();
	} catch (error) {
		console.error(error instanceof Error ? error.message : String(error));
		process.exitCode = 1;
	}
}
