// Writes src/data/missions.generated.json: each map AOT runs, its mission and
// how many robots each wave sends, read from the plugin's own files. The site
// shows exactly what a server running this repo plays.
//
//   bun scripts/missions.ts
//
// Maps and missions: the map files, addons/sourcemod/configs/aot/maps/<map>.ini
// (each map's first mission, the one it starts with), read with the repo's own
// reader (tools/map-files.ts).
// Mission list: the counts of addons/sourcemod/configs/aot/missions.cfg.
// Waves: scripts/population/<mission>.pop, or the shared template
// <template>.pop when the mission is named <map>_<template> (the same rule
// the plugin follows).
// A wave's robots are the TotalCount of every WaveSpawn that must die (not
// Support), less Tanks and bosses (a robot with UseBossHealthBar), which
// the site counts apart. The kinds of robot a mission sends come from
// scripts/mission-locals.ts.

import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

import {
	defaultMission as defaultMissionName,
	missionPopfile,
	readMapFiles,
} from "../../tools/map-files";
import { CATALOGUE_FILE, readCatalogue } from "../../tools/mission-list";
import { missionLabel, templateFolders } from "../../tools/mission-survey";
import { block, getAll, type Kv, loadPopfile } from "../../tools/popfile-kv";
import { countWave, type WaveCount } from "../../tools/popfile-waves";
import { missionLocals } from "./mission-locals";

const here = dirname(fileURLToPath(import.meta.url));
const repo = join(here, "..", "..");
const POPULATION = join(repo, "scripts/population");
const OUT = join(here, "..", "src/data/missions.generated.json");

/** Robots that must die, and Tanks and bosses apart (tools/popfile-waves.ts),
 * with every kind of robot the wave sends (scripts/mission-locals.ts), for
 * the site's wave strip. */
export type MissionWave = WaveCount & { kinds: string[] };

export interface Mission {
	/** The mission's name, from its file name: "Machine Massacre". */
	label: string;
	/** Every kind of robot the mission sends (scripts/mission-locals.ts). */
	locals: string[];
	mapId: string;
	/** The mission as the map's file names it. */
	popfile: string;
	/** The file the waves were read from, under scripts/population. */
	source: string;
	/** adv, exp, int or norm, from the name; "" when it has none. */
	tier: string;
	waves: MissionWave[];
}

/** The mission file a map's file points at, by the plugin's rule. */
function missionFile(mapId: string, popfile: string): string {
	const file = missionPopfile(mapId, popfile, [POPULATION]);
	if (file === null) {
		throw new Error(`${mapId}: no mission file for ${popfile} in ${POPULATION}`);
	}
	return file;
}

const mapFiles = await readMapFiles(repo);

/** Each map that runs as AOT and the mission it starts with. */
async function readConfig(): Promise<[string, string][]> {
	return mapFiles.flatMap((file) =>
		file.missions[0] === undefined ? [] : [[file.map, file.missions[0]] as [string, string]]
	);
}

/** Every map file AOT ships: a map with missions runs now; one with robot
 * spawns placed and no mission waits for one. */
const maps = mapFiles
	.map((file) => ({
		map: file.map,
		missions: file.missions.length,
		spawns: file.spawns.length,
	}))
	.sort((a, b) => a.map.localeCompare(b.map));

/** A mission's waves and robots, read from its file. mapId "" for a mission
 * that belongs to no one map. */
function readMission(mapId: string, popfile: string): Mission {
	const source = missionFile(mapId, popfile);
	const templates = new Map<string, Kv>();
	const { schedule } = loadPopfile(templateFolders(repo), source, templates);
	const waves = getAll(schedule, "Wave").flatMap((wave) => {
		const body = block(wave);
		return body
			? [{ ...countWave(body, templates), kinds: missionLocals(body, templates) }]
			: [];
	});
	if (waves.length === 0) {
		throw new Error(`${mapId}: ${source} has no waves`);
	}
	return {
		...missionLabel(mapId, popfile),
		locals: missionLocals(schedule, templates),
		mapId,
		popfile,
		source,
		waves,
	};
}

const missions: Mission[] = (await readConfig()).map(([mapId, popfile]) =>
	readMission(mapId, popfile)
);

/** The mission every map without one of its own runs (aot_default_mission). */
const defaultMission = readMission("", await defaultMissionName(repo));

/** The missions a server offers with !mission and the vote
 * (addons/sourcemod/configs/aot/missions.cfg): AOT's own and TF2's, and how
 * many of them belong to one map. */
const entries = readCatalogue(join(repo, CATALOGUE_FILE));
if (entries === null) {
	throw new Error(`no mission list: ${CATALOGUE_FILE}`);
}
const everyMap = entries.filter((entry) => entry.map === "");
const catalogue = {
	/** Offered on every map: AOT's own and TF2's. */
	aot: everyMap.filter((entry) => entry.source === "aot").length,
	/** Made for one map, offered only there. */
	forOneMap: entries.length - everyMap.length,
	tf2: everyMap.filter((entry) => entry.source === "tf2").length,
	everyMap: everyMap.length,
};

const text = `${JSON.stringify({ catalogue, defaultMission, maps, missions }, null, "\t")}\n`;
mkdirSync(dirname(OUT), { recursive: true });
const before = existsSync(OUT) ? readFileSync(OUT, "utf8") : "";
if (before !== text) {
	writeFileSync(OUT, text);
}
console.log(
	missions
		.map(
			(m) =>
				`${m.mapId}: ${m.label} (${m.tier || "mission"}), ${m.waves.length} waves, robots ${m.waves.map((w) => w.robots).join(" ")}`
		)
		.join("\n")
);
