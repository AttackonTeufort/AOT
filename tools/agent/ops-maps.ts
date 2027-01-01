// The agent tools for maps: reading a map's .bsp and its map file, and
// changing the map file one line at a time.

import { existsSync } from "node:fs";
import { readFile } from "node:fs/promises";

import { updateFileAtomic } from "../atomic-write";
import { type BspEntity, entityValue, readBsp } from "../bsp";
import { builtInMaps, checkMapFile, checkMapFiles, type MapFileCheck } from "../map-check";
import { addMission, addRemoval, addSpawn, type MapSection, newMapFileText, removeLines } from "../map-file-edit";
import { defaultMission, type MapFile, missionPopfile, parseMapFile } from "../map-files";
import { filterEntities, findMapFiles, mapKind, surveyMap } from "../map-survey";
import { findMission, shippedFolders, surveyMission } from "../mission-survey";
import { repoRoot } from "../aot-files";
import { MAP_PARAM, mapFilePath, mapNameOf, MAPS_DIR_PARAM, mapsDirOf, ROOT_PARAM, rootOf } from "./context";
import { amount, type Args, flag, type Operation, text, ToolError } from "./registry";

/** exists: the folder has the file. shipped: it does not, and this is the one AOT ships, which runs until the folder has its own. */
type Loaded = { exists: boolean; file: MapFile | null; path: string; shipped: boolean; text: string };

async function loadMapFile(root: string, map: string): Promise<Loaded> {
	const own = mapFilePath(root, map);
	const exists = existsSync(own);
	const path = exists ? own : mapFilePath(repoRoot, map);
	if (!existsSync(path)) {
		return { exists: false, file: null, path: own, shipped: false, text: "" };
	}
	const content = await readFile(path, "utf8");
	return { exists, file: parseMapFile(map, content), path, shipped: !exists, text: content };
}

type Saved = MapFileCheck & { changed: boolean; copiedFrom?: string; created: boolean; path: string; text: string };

/**
 * Applies a change to a map's file and says what the file holds now. A
 * folder without the file gets one: a copy of the file AOT ships for the
 * map, since a pack's file replaces that one on a server, else a new file.
 */
async function changeMapFile(args: Args, change: (text: string) => string): Promise<Saved> {
	const root = rootOf(args);
	const map = mapNameOf(args);
	const path = mapFilePath(root, map);
	const loaded = await loadMapFile(root, map);
	const start = loaded.shipped ? loaded.text : newMapFileText(map);
	// Read, changed and written as one step (tools/atomic-write.ts): two calls at
	// once both land, a retried call changes nothing the second time, and a
	// server reading the file never sees half of it.
	const { after, before } = await updateFileAtomic(path, (current) => {
		try {
			return change(current ?? start);
		} catch (error) {
			throw new ToolError(error instanceof Error ? error.message : String(error));
		}
	});
	const changed = after !== before;
	const created = before === null && changed;
	return { ...checkMapFile(parseMapFile(map, after), root), changed, ...(created && loaded.shipped ? { copiedFrom: loaded.path } : {}), created, path, text: after };
}

/** The mission a map starts with and where it comes from, by the plugin's order (missions.inc). */
async function startMission(root: string, map: string, file: MapFile | null) {
	const listed = file?.missions[0];
	const name = listed ?? (await defaultMission(repoRoot));
	const popfile = missionPopfile(map, name, shippedFolders(root));
	const found = popfile === null ? null : findMission(popfile, root);
	const survey = found === null ? null : surveyMission(found.path, root);
	return {
		file: popfile,
		name,
		problems: survey === null ? [`mission ${name} has no file in scripts/population`] : survey.problems,
		source:
			listed === undefined
				? "aot_default_mission when it names a mission; by default (random) each load picks one the map can run"
				: file?.fixed
					? "the first mission of the map's file, which says fixed = yes"
					: "the first mission of the map's file when aot_default_mission names a mission; by default (random) each load picks one the map can run",
		spawnNames: survey?.spawnNames ?? [],
		waves: survey?.waves.length ?? 0,
	};
}

/** An entity as JSON: its class, name and place, and every key (a key given more than once holds a list). */
function entityJson(entity: BspEntity) {
	const keys: Record<string, string | string[]> = {};
	for (const [key, value] of entity.pairs) {
		const have = keys[key];
		keys[key] = have === undefined ? value : Array.isArray(have) ? [...have, value] : [have, value];
	}
	return { classname: entity.classname, keys, origin: entityValue(entity, "origin") ?? "", targetname: entityValue(entity, "targetname") ?? "" };
}

const mapsList: Operation = {
	command: ["maps"],
	description:
		"Lists the map files of a folder (addons/sourcemod/configs/aot/maps/<map>.ini) with each one's missions, hand-placed spawn points, removals and problems. A map needs no file to run AOT: with none it runs the default mission. With all, also names the maps built into TF2 that have no file.",
	name: "maps_list",
	params: [
		ROOT_PARAM,
		{ description: "Only maps whose name has this text.", name: "query", type: "string" },
		{ description: "Also list the maps built into TF2 that have no map file.", name: "all", type: "boolean" },
	],
	run: async (args) => {
		const root = rootOf(args);
		const query = text(args, "query").toLowerCase();
		const files = (await checkMapFiles(root)).filter((file) => file.map.includes(query));
		const builtIn = await builtInMaps();
		const have = new Set(files.map((file) => file.map));
		return {
			builtInMaps: builtIn.size,
			defaultMission: await defaultMission(repoRoot),
			mapFiles: files,
			root,
			...(flag(args, "all") ? { withoutFile: [...builtIn].filter((map) => !have.has(map) && map.includes(query)).sort() } : {}),
		};
	},
	summary: "List the map files of a folder",
	writes: false,
};

const mapSurvey: Operation = {
	command: ["map", "survey"],
	description:
		"Reads a map's .bsp and says what AOT would do with it, without a server: its game mode, where the robots would come out and from how many spawn rooms, what they walk to, RED's spawn points and resupply cabinets, whether it has a navigation mesh, its map file if it has one, and the mission it would start with. Start here before adapting a map. problems must be fixed; notes are things to check in the game.",
	name: "map_survey",
	params: [MAP_PARAM, ROOT_PARAM, MAPS_DIR_PARAM],
	run: async (args) => {
		const root = rootOf(args);
		const map = mapNameOf(args);
		const loaded = await loadMapFile(root, map);
		const survey = await surveyMap(map, mapsDirOf(args), loaded.file);
		return {
			...survey,
			mapFile: loaded.file === null ? null : { path: loaded.path, ...checkMapFile(loaded.file, root) },
			mission: survey.kind === "normal" ? await startMission(root, map, loaded.file) : null,
			root,
		};
	},
	summary: "Say what AOT would do with a map, from its .bsp",
	writes: false,
};

const mapEntities: Operation = {
	command: ["map", "entities"],
	description:
		"Lists entities of a map's .bsp with every key, filtered by class (func_door, or a prefix such as func_respawnroom*) and by targetname. Use it to find the name of a door or a visualizer to put under [remove], or the exact place of a spawn point, a control point or a flag.",
	name: "map_entities",
	params: [
		MAP_PARAM,
		{ description: "The entity class, or a prefix that ends in *. Default: every class.", name: "class", type: "string" },
		{ description: "The entity's targetname. Default: any.", name: "name", type: "string" },
		{ description: "The most entities to return. Default 50.", name: "limit", type: "number" },
		MAPS_DIR_PARAM,
	],
	run: async (args) => {
		const map = mapNameOf(args);
		const found = findMapFiles(map, mapsDirOf(args));
		if (found.bsp === null) {
			throw new ToolError(`${map}.bsp is not in ${mapsDirOf(args)}`);
		}
		const matches = filterEntities(await readBsp(found.bsp), text(args, "class"), text(args, "name"));
		const limit = Math.max(1, Math.floor(amount(args, "limit", 50)));
		return { entities: matches.slice(0, limit).map(entityJson), map, shown: Math.min(limit, matches.length), total: matches.length };
	},
	summary: "List a map's entities by class and name",
	writes: false,
};

const mapShow: Operation = {
	command: ["map", "show"],
	description: "Shows a map's file: its text, what AOT reads from it (missions, spawn points, removals) and every problem the plugin would name when the map loads.",
	name: "map_show",
	params: [MAP_PARAM, ROOT_PARAM],
	run: async (args) => {
		const root = rootOf(args);
		const map = mapNameOf(args);
		const loaded = await loadMapFile(root, map);
		if (loaded.file === null) {
			return { exists: false, kind: mapKind(map), map, note: "the map has no file here: it runs the default mission with robots from BLU's spawn points", path: loaded.path };
		}
		const note = loaded.shipped ? { note: "the folder has no file for this map: this is the one AOT ships. A change copies it into the folder first" } : {};
		return { exists: loaded.exists, kind: mapKind(map), ...note, path: loaded.path, ...checkMapFile(loaded.file, root), spawnPoints: loaded.file.spawns, text: loaded.text };
	},
	summary: "Show a map's file and its problems",
	writes: false,
};

const mapAddMission: Operation = {
	command: ["map", "add-mission"],
	description:
		"Lists a mission in a map's file, making the file when the folder has none (from the one AOT ships for the map, when there is one). The first mission listed is the one the map starts with; first moves this one there. A mission named <map>_<template> loads scripts/population/<map>_<template>.pop or, with no such file, the shared template <template>.pop. The result names a mission whose file is missing as a problem.",
	name: "map_add_mission",
	params: [
		MAP_PARAM,
		{ description: "The mission's name: letters, digits, _ and - only, for example cp_gorge_adv_wormhole_wreck.", name: "mission", positional: true, required: true, type: "string" },
		{ description: "Make it the mission the map starts with.", name: "first", type: "boolean" },
		ROOT_PARAM,
	],
	run: (args) => changeMapFile(args, (content) => addMission(content, text(args, "mission"), flag(args, "first"))),
	summary: "List a mission in a map's file",
	writes: true,
};

const mapAddSpawn: Operation = {
	command: ["map", "add-spawn"],
	description:
		"Places a robot spawn point by hand in a map's file, under [spawns]. The name is the spawn name a mission's Where uses: spawnbot for most robots, or another name such as spawnbot_giant for the robots a mission sends there. Hand-placed spawnbot points are used together with BLU's own spawn points, not instead of them. Coordinates are the map's own units, as getpos shows them in the game; z is the floor, not the eyes.",
	name: "map_add_spawn",
	params: [
		MAP_PARAM,
		{ description: "The spawn name: spawnbot, spawnbot_giant, ...", name: "name", positional: true, required: true, type: "string" },
		{ description: "x", name: "x", positional: true, required: true, type: "number" },
		{ description: "y", name: "y", positional: true, required: true, type: "number" },
		{ description: "z, at floor height", name: "z", positional: true, required: true, type: "number" },
		{ description: "The way the robot faces, in degrees. Default 0.", name: "yaw", positional: true, type: "number" },
		ROOT_PARAM,
	],
	run: (args) =>
		changeMapFile(args, (content) => addSpawn(content, text(args, "name"), [amount(args, "x", 0), amount(args, "y", 0), amount(args, "z", 0)], amount(args, "yaw", 0))),
	summary: "Place a robot spawn point by hand",
	writes: true,
};

const mapAddRemoval: Operation = {
	command: ["map", "add-removal"],
	description:
		"Names entities for AOT to take off a map while it loads, under [remove]: by targetname (one door that blocks the robots) or by class (every func_respawnroomvisualizer). Give exactly one of name and class. Find the names with map_entities.",
	name: "map_add_removal",
	params: [
		MAP_PARAM,
		{ description: "The targetname of the entities to remove.", name: "name", type: "string" },
		{ description: "The class of the entities to remove.", name: "class", type: "string" },
		ROOT_PARAM,
	],
	run: (args) => {
		const [name, classname] = [text(args, "name"), text(args, "class")];
		if ((name === "") === (classname === "")) {
			throw new ToolError("give exactly one of name (--name <targetname>) and class (--class <classname>)");
		}
		return changeMapFile(args, (content) => (name !== "" ? addRemoval(content, "name", name) : addRemoval(content, "class", classname)));
	},
	summary: "Take entities off a map as it loads",
	writes: true,
};

const SECTIONS: readonly MapSection[] = ["missions", "spawns", "starts", "remove"];

const mapRemoveLine: Operation = {
	command: ["map", "remove-line"],
	description:
		"Takes lines out of a map's file: the lines of one section with this key (mission in [missions]; a spawn name in [spawns]; blu or red in [starts]; name or class in [remove]) and, when value is given, this value. Everything else in the file stays as it was.",
	name: "map_remove_line",
	params: [
		MAP_PARAM,
		{ choices: SECTIONS, description: "The section: missions, spawns, starts or remove.", name: "section", required: true, type: "string" },
		{ description: "The key of the lines to remove.", name: "key", required: true, type: "string" },
		{ description: "Only lines with this value, for example one mission's name or one point's \"x y z\".", name: "value", type: "string" },
		ROOT_PARAM,
	],
	run: async (args) => {
		const loaded = await loadMapFile(rootOf(args), mapNameOf(args));
		if (loaded.file === null) {
			throw new ToolError(`${loaded.path} is not there: the map has no file to take a line from`);
		}
		const value = args.value === undefined ? undefined : text(args, "value");
		let removed = 0;
		const saved = await changeMapFile(args, (content) => {
			const result = removeLines(content, text(args, "section") as MapSection, text(args, "key"), value);
			removed = result.removed;
			if (loaded.shipped && removed === 0) {
				throw new ToolError("the map's file has no such line");
			}
			return result.text;
		});
		return { ...saved, removed };
	},
	summary: "Take lines out of a map's file",
	writes: true,
};

export const mapOperations: readonly Operation[] = [mapsList, mapSurvey, mapEntities, mapShow, mapAddMission, mapAddSpawn, mapAddRemoval, mapRemoveLine];
