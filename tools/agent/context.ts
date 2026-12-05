// Where the agent tools work: the folder whose maps and missions they read
// and change, and the TF2 maps folder they read .bsp files from. Each comes
// from the call's own argument first, then from the environment.

import { existsSync } from "node:fs";
import { join, resolve } from "node:path";

import { repoRoot } from "../aot-files";
import { MAP_FILE_DIR } from "../map-files";
import { type Args, type Param, text, ToolError } from "./registry";

export const ROOT_PARAM: Param = {
	description:
		"The folder to work in, laid out like a server's tf/ folder: a map pack, a server's tf/ or the AOT checkout. Default: the environment variable AOT_ROOT, else the AOT checkout.",
	name: "root",
	type: "string",
};

export const MAPS_DIR_PARAM: Param = {
	description:
		"A TF2 maps folder holding the map's .bsp, for example <server>/tf/maps. Default: the environment variable AOT_TF_MAPS, else <AOT_SERVER>/tf/maps.",
	name: "maps_dir",
	type: "string",
};

export const MAP_PARAM: Param = {
	description: "The map's name as its file is named, without .bsp: cp_gorge. A Workshop map without workshop/ and its .ugc<id> ending.",
	name: "map",
	positional: true,
	required: true,
	type: "string",
};

/** The folder laid out like tf/ that a call works in. */
export function rootOf(args: Args): string {
	return resolve(text(args, "root") || process.env.AOT_ROOT || repoRoot);
}

/** True when the folder a call works in is the AOT checkout itself. */
export const isCheckout = (root: string) => resolve(root) === resolve(repoRoot);

/** The TF2 maps folder of a call; throws when none is named and none is set. */
export function mapsDirOf(args: Args): string {
	const server = process.env.AOT_SERVER;
	const folder = text(args, "maps_dir") || process.env.AOT_TF_MAPS || (server ? join(server, "tf", "maps") : "");
	if (folder === "") {
		throw new ToolError(
			"no TF2 maps folder: pass maps_dir (--maps-dir <server>/tf/maps), or set AOT_TF_MAPS to it, or AOT_SERVER to the server's folder. The map's .bsp is read from there"
		);
	}
	if (!existsSync(folder)) {
		throw new ToolError(`the TF2 maps folder ${folder} is not there`);
	}
	return resolve(folder);
}

/** A map's name as AOT names its file: lower case, without workshop/, .ugc<id> and .bsp. Throws on a name no file can have. */
export function mapNameOf(args: Args): string {
	const name = text(args, "map")
		.trim()
		.toLowerCase()
		.replace(/^workshop[\\/]/, "")
		.replace(/\.bsp$/, "")
		.replace(/\.ugc\d+$/, "");
	if (!/^[a-z0-9_.-]+$/.test(name) || name.includes("..")) {
		throw new ToolError(`"${text(args, "map")}" is not a map name: letters, digits, _, - and . only`);
	}
	return name;
}

/** The path of a map's file in a folder laid out like tf/. */
export const mapFilePath = (root: string, map: string) => join(root, MAP_FILE_DIR, `${map}.ini`);
