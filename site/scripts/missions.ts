// Writes src/data/missions.generated.json: each map AOT runs, its mission and
// how many robots each wave sends, read from the plugin's own files. The site
// shows exactly what a server running this repo plays.
//
//   bun scripts/missions.ts
//
// Maps and missions: the map files, addons/sourcemod/configs/aot/maps/<map>.ini
// (each map's first mission, the one it starts with), read with the repo's own
// reader (tools/map-files.ts).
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

import { missionPopfile, readMapFiles } from "../../tools/map-files";
import { botAttributes, missionLocals } from "./mission-locals";
import {
	block,
	get,
	getAll,
	type Kv,
	loadPopfile,
	lower,
	str,
} from "./popfile-kv";

const here = dirname(fileURLToPath(import.meta.url));
const repo = join(here, "..", "..");
const POPULATION = join(repo, "scripts/population");
/** Where #base files are looked for: the missions, then the copies of TF2's
 * robot_standard, robot_giant and robot_gatebot templates the repo keeps. */
const TEMPLATE_FOLDERS = [
	POPULATION,
	join(repo, "assets/_popfiles/popfiles/_tank"),
	join(repo, "assets/_popfiles/popfiles"),
];
const OUT = join(here, "..", "src/data/missions.generated.json");

const TIERS: Record<string, string> = {
	adv: "adv",
	exp: "exp",
	int: "int",
	norm: "norm",
};

export interface MissionWave {
	/** Robots that must die, not counting Tanks and bosses. */
	robots: number;
	/** Tanks and bosses. */
	bosses: number;
}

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

/** True when the spawner sends a Tank or a boss, anywhere inside it. */
function sendsBoss(kv: Kv, templates: Map<string, Kv>): boolean {
	for (const [key, value] of kv) {
		const body = block(value);
		if (!body) {
			continue;
		}
		switch (lower(key)) {
			case "tank":
				return true;
			case "tfbot":
				if (botAttributes(body, templates).includes("usebosshealthbar")) {
					return true;
				}
				break;
			case "squad":
			case "randomchoice":
			case "mob":
				if (sendsBoss(body, templates)) {
					return true;
				}
				break;
			default:
				break;
		}
	}
	return false;
}

function readWave(wave: Kv, templates: Map<string, Kv>): MissionWave {
	const counts = { bosses: 0, robots: 0 };
	for (const value of getAll(wave, "WaveSpawn")) {
		const body = block(value);
		if (!body || str(get(body, "Support")) !== undefined) {
			continue;
		}
		const total = Math.max(0, Math.floor(Number(str(get(body, "TotalCount")) ?? 0)));
		if (!Number.isFinite(total) || total === 0) {
			continue;
		}
		if (sendsBoss(body, templates)) {
			counts.bosses += total;
		} else {
			counts.robots += total;
		}
	}
	return counts;
}

/** "cp_badlands_adv_machine_massacre" on cp_badlands: "Machine Massacre". */
function missionLabel(mapId: string, popfile: string): { label: string; tier: string } {
	const rest = popfile.startsWith(`${mapId}_`)
		? popfile.slice(mapId.length + 1)
		: popfile;
	const [first = "", ...words] = rest.split("_");
	const tier = TIERS[first] ?? "";
	const named = tier ? words : [first, ...words];
	const label = named
		.filter(Boolean)
		.map((word) => word[0]?.toUpperCase() + word.slice(1))
		.join(" ");
	return { label, tier };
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

const missions: Mission[] = (await readConfig()).map(([mapId, popfile]) => {
	const source = missionFile(mapId, popfile);
	const templates = new Map<string, Kv>();
	const { schedule } = loadPopfile(TEMPLATE_FOLDERS, source, templates);
	const waves = getAll(schedule, "Wave").flatMap((wave) => {
		const body = block(wave);
		return body ? [readWave(body, templates)] : [];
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
});

const text = `${JSON.stringify({ maps, missions }, null, "\t")}\n`;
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
