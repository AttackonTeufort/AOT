// AOT's map files, addons/sourcemod/configs/aot/maps/<map>.ini, read the way
// the plugin reads them (scripting/aot/ini.inc and map_file.inc):
//
//   [missions]                   the first one is the mission the map starts with
//   mission = adv_wormhole_wreck
//   [spawns]                     hand-placed robot spawn points
//   spawnbot = x y z             or x y z yaw; the key is the spawn name
//   [starts]                     where the robots start instead of in the team's base
//   blu = x y z                  or x y z yaw; red = for robots on RED's side
//   [remove]                     entities taken off the map while it loads
//   name = door_lightblock
//   class = func_respawnroomvisualizer
//
// Used by the release (tools/aot-files.ts), the checks (tools/check-maps.ts,
// tools/host-check.ts) and the site (site/scripts/missions.ts).

import { existsSync } from "node:fs";
import { readdir, readFile } from "node:fs/promises";
import { join } from "node:path";

/** Where the map files are, under a server's tf/ folder (and under the repo). */
export const MAP_FILE_DIR = "addons/sourcemod/configs/aot/maps";

/**
 * The longest line, section name, key, value and mission name the plugin
 * reads, in bytes (scripting/aot/ini.inc AOT_INI_*, aot.inc AOT_MAX_MISSION;
 * each limit there is one more, for the end of the string).
 */
export const INI_LIMITS = { key: 63, line: 1000, mission: 95, section: 31, spawnNumber: 23, value: 191 } as const;

/** One "key = value" line of an INI file. */
type IniLine = {
	/** The line is neither a comment, a [section] nor "key = value". */
	bad: boolean;
	/** The line, its key or its value is longer than the plugin reads; it is bad too. */
	tooLong: boolean;
	key: string;
	/** The line of the file, from 1. */
	number: number;
	/** In lower case; "" before the first [section]. */
	section: string;
	value: string;
};

export type MapSpawn = { name: string; origin: [number, number, number]; yaw: number };

export type MapFile = {
	/** The map, from the file's name, in lower case. */
	map: string;
	/** In the file's order, each once; the first is the mission the map starts with when it is fixed. */
	missions: string[];
	/** [missions] fixed = yes: the map always starts with its first mission, never a random one. */
	fixed?: boolean;
	/** What is wrong with the file, one line of text each. */
	problems: string[];
	removeClasses: string[];
	removeNames: string[];
	spawns: MapSpawn[];
	/** [starts]: named blu or red, the side the robots are on. */
	starts: MapSpawn[];
};

// SourceMod's TrimString and the plugin's comment rule know ASCII white space only.
const COMMENT = /[ \t](?:;|\/\/).*$/;
const SPACE = /^[ \t\r\n\v\f]+|[ \t\r\n\v\f]+$/g;
const SAFE_MISSION = /^[A-Za-z0-9_-]+$/;
const SAFE_NAME = /^[A-Za-z0-9_.-]+$/;
const NUMBER = /^[+-]?(?:\d+\.?\d*|\.\d+)$/;

const bytes = (text: string) => Buffer.byteLength(text, "utf8");
const trim = (text: string) => text.replace(SPACE, "");

/** One pair of double quotes taken off a value: "a b" is a b. A lone " stays. */
function stripQuotes(value: string): string {
	return value.length >= 2 && value.startsWith('"') && value.endsWith('"') ? value.slice(1, -1) : value;
}

/** The lines of an INI file's text, in the order of the file, as scripting/aot/ini.inc reads them. */
export function parseIni(text: string): IniLine[] {
	const lines: IniLine[] = [];
	let section = "";
	text
		.replace(/^﻿/, "")
		.split(/\r?\n/)
		.forEach((raw, index) => {
			const first = trim(raw);
			// A comment may be as long as it likes.
			if (first === "" || first.startsWith(";") || first.startsWith("#") || first.startsWith("//")) {
				return;
			}
			const number = index + 1;
			const line = trim(first.replace(COMMENT, ""));
			if (bytes(raw.replace(/\r$/, "")) > INI_LIMITS.line) {
				lines.push({ bad: true, key: "", number, section, tooLong: true, value: line });
				return;
			}
			if (line.startsWith("[") && line.endsWith("]") && line.length > 2) {
				section = trim(line.slice(1, -1)).toLowerCase();
				return;
			}
			const equals = line.indexOf("=");
			if (equals <= 0) {
				lines.push({ bad: true, key: "", number, section, tooLong: false, value: line });
				return;
			}
			const key = trim(line.slice(0, equals));
			const rawValue = trim(line.slice(equals + 1));
			const tooLong = bytes(key) > INI_LIMITS.key || bytes(rawValue) > INI_LIMITS.value;
			lines.push({ bad: tooLong || key === "", key, number, section, tooLong, value: stripQuotes(rawValue) });
		});
	return lines;
}

/** "x y z" or "x y z yaw"; null for anything else. */
function readSpawn(name: string, value: string): MapSpawn | null {
	const parts = value.split(/[ \t]+/).filter(Boolean);
	const plain = (part: string) => NUMBER.test(part) && part.length <= INI_LIMITS.spawnNumber;
	if (parts.length < 3 || parts.length > 4 || !parts.every(plain)) {
		return null;
	}
	const [x, y, z, yaw = 0] = parts.map(Number) as [number, number, number, number?];
	return { name, origin: [x, y, z], yaw };
}

/** A map file's text as the plugin understands it, with what is wrong with it. */
export function parseMapFile(map: string, text: string): MapFile {
	const file: MapFile = { map: map.toLowerCase(), missions: [], problems: [], removeClasses: [], removeNames: [], spawns: [], starts: [] };
	for (const line of parseIni(text)) {
		const at = `line ${line.number}:`;
		if (line.tooLong) {
			const { key, line: length, value } = INI_LIMITS;
			file.problems.push(`${at} too long: a line may have ${length} characters, a key ${key} and a value ${value}`);
		} else if (line.bad) {
			file.problems.push(`${at} "${line.value}" is not "key = value"`);
		} else if (line.section === "missions") {
			if (line.key.toLowerCase() === "fixed") {
				const value = line.value.toLowerCase();
				if (value === "yes" || value === "no") file.fixed = value === "yes";
				else file.problems.push(`${at} fixed is yes or no, not "${line.value}"`);
			} else if (line.key.toLowerCase() !== "mission") {
				file.problems.push(`${at} [missions] takes "mission = <name>" and "fixed = yes" lines, not "${line.key}"`);
			} else if (!SAFE_MISSION.test(line.value)) {
				file.problems.push(`${at} mission "${line.value}" may only have letters, digits, _ and -`);
			} else if (line.value.length > INI_LIMITS.mission) {
				file.problems.push(`${at} mission ${line.value} is longer than ${INI_LIMITS.mission} characters`);
			} else if (!file.missions.includes(line.value)) {
				file.missions.push(line.value);
			}
		} else if (line.section === "spawns") {
			const spawn = readSpawn(line.key, line.value);
			if (!SAFE_NAME.test(line.key) || line.key.includes("..")) {
				file.problems.push(`${at} spawn name "${line.key}" may only have letters, digits, _, - and .`);
			} else if (spawn === null) {
				file.problems.push(`${at} ${line.key} = "${line.value}" is not "x y z" or "x y z yaw"`);
			} else {
				file.spawns.push(spawn);
			}
		} else if (line.section === "starts") {
			const start = readSpawn(line.key.toLowerCase(), line.value);
			if (!["blu", "red"].includes(line.key.toLowerCase())) {
				file.problems.push(`${at} [starts] takes "blu = x y z" and "red = x y z" lines, not "${line.key}"`);
			} else if (start === null) {
				file.problems.push(`${at} ${line.key} = "${line.value}" is not "x y z" or "x y z yaw"`);
			} else {
				file.starts.push(start);
			}
		} else if (line.section === "remove") {
			const key = line.key.toLowerCase();
			if (key !== "name" && key !== "class") {
				file.problems.push(`${at} [remove] takes "name = <targetname>" and "class = <classname>" lines, not "${line.key}"`);
			} else if (line.value === "") {
				file.problems.push(`${at} ${line.key} has no value`);
			} else if (key === "name") {
				file.removeNames.push(line.value);
			} else {
				file.removeClasses.push(line.value.toLowerCase());
			}
		} else {
			file.problems.push(`${at} [${line.section}] is not a section AOT reads (missions, spawns, starts, remove)`);
		}
	}
	return file;
}

/** Every map file of a folder laid out like tf/ (the repo, a release, a map pack), by map name. */
export async function readMapFiles(root: string): Promise<MapFile[]> {
	const folder = join(root, MAP_FILE_DIR);
	if (!existsSync(folder)) {
		return [];
	}
	const names = (await readdir(folder)).filter((name) => name.toLowerCase().endsWith(".ini")).sort();
	return Promise.all(
		names.map(async (name) => parseMapFile(name.slice(0, -4), await readFile(join(folder, name), "utf8")))
	);
}

/**
 * The population file a mission loads on a map, by the plugin's rule
 * (AOT_GetPopfileLoadName): <mission>.pop, or the shared template
 * <template>.pop when the mission is named <map>_<template>. Null when
 * neither is in any of the folders.
 */
export function missionPopfile(map: string, mission: string, populationFolders: readonly string[]): string | null {
	const has = (name: string) => populationFolders.some((folder) => existsSync(join(folder, name)));
	if (has(`${mission}.pop`)) {
		return `${mission}.pop`;
	}
	const prefix = `${map.toLowerCase()}_`;
	if (mission.toLowerCase().startsWith(prefix) && mission.length > prefix.length && has(`${mission.slice(prefix.length)}.pop`)) {
		return `${mission.slice(prefix.length)}.pop`;
	}
	return null;
}

/**
 * The mission every playable map with none of its own runs: the default of
 * aot_default_mission, read from the plugin (scripting/aot/missions.inc).
 */
export async function defaultMission(root: string): Promise<string> {
	const source = await readFile(join(root, "addons/sourcemod/scripting/aot/missions.inc"), "utf8");
	const name = /#define\s+AOT_DEFAULT_MISSION\s+"([^"]*)"/.exec(source)?.[1];
	if (!name) {
		throw new Error("scripting/aot/missions.inc does not define AOT_DEFAULT_MISSION");
	}
	return name;
}
