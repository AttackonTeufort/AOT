// The files of an Attack on Teufort install, as paths under a server's tf/
// folder. The repo is laid out like that folder, so each file's path in the
// repo is also its path on the server. Used by tools/package.ts (the release)
// and tools/ci.ts (the build check). Plugins that build on AOT, such as
// Renown, read this list too.

import { readdir, readFile } from "node:fs/promises";
import { join, resolve } from "node:path";

import { MAP_FILE_DIR } from "./map-files";
import { phraseFiles } from "./phrase-files";
import { popfileBaseNames } from "./popfile-kv";

// import.meta.dirname, not Bun's own import.meta.dir: the site's type check
// reads this file with Node's types.
export const repoRoot = resolve(import.meta.dirname, "..");
const sourcemod = join(repoRoot, "addons/sourcemod");
const scripting = join(sourcemod, "scripting");
const population = join(repoRoot, "scripts/population");

/** One file: from (absolute, in the repo) to (relative to tf/). */
export type AotFile = { from: string; to: string };

const file = (to: string): AotFile => ({ from: join(repoRoot, to), to });

/** The #base files a population file names. */
export async function popfileBases(path: string): Promise<string[]> {
	return popfileBaseNames(await readFile(path, "utf8"));
}

/**
 * The population files AOT ships: every mission in scripts/population and
 * every #base file of them the repo has. Templates TF2 ships inside its VPKs
 * (robot_standard.pop, robot_giant.pop, ...) are not in the repo and need no
 * copy. A #base file that is in neither fails the build, as TF2 would crash
 * loading that mission.
 */
export async function aotPopfiles(): Promise<string[]> {
	const names = (await readdir(population)).filter((name) => name.toLowerCase().endsWith(".pop"));
	const lower = new Map(names.map((name) => [name.toLowerCase(), name]));
	const result = new Set<string>();
	const queue = names.filter((name) => !/^robot_/i.test(name));
	while (queue.length > 0) {
		const wanted = queue.shift() as string;
		const name = lower.get(wanted.toLowerCase());
		if (name === undefined) {
			if (!STOCK_TEMPLATES.has(wanted.toLowerCase())) {
				throw new Error(`a mission names #base ${wanted}, which is neither in scripts/population nor in TF2`);
			}
			continue;
		}
		if (result.has(name)) {
			continue;
		}
		result.add(name);
		for (const base of await popfileBases(join(population, name))) {
			queue.push(base.toLowerCase().endsWith(".pop") ? base : `${base}.pop`);
		}
	}
	return [...result].sort();
}

/** The robot templates TF2 ships in its VPKs (tf/scripts/population). */
export const STOCK_TEMPLATES = new Set([
	"robot_standard.pop",
	"robot_giant.pop",
	"robot_gatebot.pop",
]);

/** The mission list the plugin offers, written by tools/mission-catalog.ts. */
export const MISSION_CATALOG = "addons/sourcemod/configs/aot/missions.cfg";

/** The TF2 function AOT looks up by name (scripting/aot/wave_end.inc). */
export const GAMEDATA = "addons/sourcemod/gamedata/aot.games.txt";

/** What the server runs: the gamedata, the texts in every language, the map files, the autoexec config, the Workshop map configs, the mission list and the missions. */
export async function aotRuntimeFiles(): Promise<AotFile[]> {
	const files = [file(GAMEDATA), file("cfg/sourcemod/aot.cfg"), file("cfg/aot_workshop_maps.cfg"), file("cfg/mapcycle_aot_workshop.txt"), file(MISSION_CATALOG), ...phraseFiles().map(file)];
	for (const name of (await readdir(join(repoRoot, MAP_FILE_DIR))).sort()) {
		if (name.endsWith(".ini")) {
			files.push(file(`${MAP_FILE_DIR}/${name}`));
		}
	}
	for (const name of await aotPopfiles()) {
		files.push(file(`scripts/population/${name}`));
	}
	return files;
}

/** The source, for people who build on AOT or build it themselves. */
export async function aotSourceFiles(): Promise<AotFile[]> {
	const files = [
		file("addons/sourcemod/scripting/aot.sp"),
		file("addons/sourcemod/scripting/include/aot.inc"),
		file("addons/sourcemod/scripting/include/aot_popfiles.inc"),
		file("addons/sourcemod/scripting/include/navfile.inc"),
		file("addons/sourcemod/scripting/include/updater.inc"),
	];
	for (const name of (await readdir(join(scripting, "aot"))).sort()) {
		if (name.endsWith(".inc")) {
			files.push(file(`addons/sourcemod/scripting/aot/${name}`));
		}
	}
	return [...files, ...aotExamplePlugins];
}

/**
 * Example plugins built on AOT's API: shipped as source with the release and
 * built by tools/ci.ts, so they keep compiling against include/aot.inc.
 */
export const aotExamplePlugins: AotFile[] = [file("addons/sourcemod/scripting/examples/aot_missions_menu.sp")];

/**
 * The example map pack: a folder laid out like tf/ that adds a map and a
 * mission to an AOT server. Not part of the release; tools/ci.ts checks it
 * and tools/host-check.ts --pack runs it.
 */
export const aotExamplePack = join(repoRoot, "examples/map-pack");

/**
 * The test plugins: built by tools/ci.ts, run by tools/host-check.ts, never
 * part of the release.
 */
export const aotTestFiles: AotFile[] = [
	file("addons/sourcemod/scripting/tests/aot_host_check.sp"),
	file("addons/sourcemod/scripting/tests/aot_tank_scale_test.sp"),
	file("addons/sourcemod/scripting/tests/aot_command_words_test.sp"),
	file("addons/sourcemod/scripting/tests/aot_stuck_places_test.sp"),
	file("addons/sourcemod/scripting/tests/aot_nav_climb_test.sp"),
	file("addons/sourcemod/scripting/tests/aot_reach_test.sp"),
	file("addons/sourcemod/scripting/tests/aot_team_vote_test.sp"),
	file("addons/sourcemod/scripting/tests/aot_mode_early_test.sp"),
	file("addons/sourcemod/scripting/tests/aot_cp_test.sp"),
	file("addons/sourcemod/scripting/tests/aot_tank_cart_test.sp"),
	file("addons/sourcemod/scripting/tests/aot_tank_hit_test.sp"),
];
/** Includes of the test plugins: line-checked, not compiled on their own. */
export const aotTestIncludes: AotFile[] = [
	file("addons/sourcemod/scripting/tests/aot_host_check/map_state.inc"),
	file("addons/sourcemod/scripting/tests/aot_host_check/sweep.inc"),
	file("addons/sourcemod/scripting/tests/aot_tank_cart_test/measure.inc"),
	file("addons/sourcemod/scripting/tests/aot_tank_cart_test/setup.inc"),
	file("addons/sourcemod/scripting/tests/aot_tank_cart_test/shown.inc"),
	file("addons/sourcemod/scripting/tests/aot_tank_hit_test/bar.inc"),
	file("addons/sourcemod/scripting/tests/aot_tank_hit_test/count.inc"),
	file("addons/sourcemod/scripting/tests/aot_tank_hit_test/drive.inc"),
	file("addons/sourcemod/scripting/tests/aot_tank_hit_test/launch.inc"),
	file("addons/sourcemod/scripting/tests/aot_tank_hit_test/model.inc"),
	file("addons/sourcemod/scripting/tests/aot_tank_hit_test/players.inc"),
	file("addons/sourcemod/scripting/tests/aot_tank_hit_test/setup.inc"),
	file("addons/sourcemod/scripting/tests/aot_tank_hit_test/shots.inc"),
];
/** The release's own files: the README (install, settings, the API), the license and the two lists the README names for everything else. */
export const aotDocs: AotFile[] = ["README.md", "LICENSE", "LICENSE-CONTENT.md", "THIRD_PARTY.md"].map(file);

/** Whether a file of the release is one of those, which a server does not need. */
export const isAotDoc = (path: string): boolean => aotDocs.some((doc) => doc.to === path);

export const aotScripting = scripting;

/** AOT's version, from aot.sp (AOT_VERSION). */
export async function aotVersion(): Promise<string> {
	const source = await readFile(join(scripting, "aot.sp"), "utf8");
	const version = /#define\s+AOT_VERSION\s+"([^"]+)"/.exec(source)?.[1];
	if (!version) {
		throw new Error("aot.sp has no AOT_VERSION");
	}
	return version;
}
