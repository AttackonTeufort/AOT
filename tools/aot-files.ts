// The files of an Attack on Teufort install, as paths under a server's tf/
// folder. The repo is laid out like that folder, so each file's path in the
// repo is also its path on the server. Used by tools/package.ts (the release)
// and tools/ci.ts (the build check). Plugins that build on AOT, such as
// Renown, read this list too.

import { readdir, readFile } from "node:fs/promises";
import { join, resolve } from "node:path";

export const repoRoot = resolve(import.meta.dir, "..");
const sourcemod = join(repoRoot, "addons/sourcemod");
const scripting = join(sourcemod, "scripting");
const population = join(repoRoot, "scripts/population");

/** One file: from (absolute, in the repo) to (relative to tf/). */
export type AotFile = { from: string; to: string };

const file = (to: string): AotFile => ({ from: join(repoRoot, to), to });

/** The #base files a population file names. */
async function popfileBases(path: string): Promise<string[]> {
	const text = await readFile(path, "utf8");
	return [...text.matchAll(/^\s*#base\s+"?([^"\r\n/]+?)"?\s*(?:\/\/.*)?$/gim)].map((match) => (match[1] ?? "").trim());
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
const STOCK_TEMPLATES = new Set([
	"robot_standard.pop",
	"robot_giant.pop",
	"robot_gatebot.pop",
]);

/** What the server runs: the configs, the autoexec config and the missions. */
export async function aotRuntimeFiles(): Promise<AotFile[]> {
	const files = [
		file("addons/sourcemod/configs/aot/popfiles.cfg"),
		file("addons/sourcemod/configs/aot/map_entities.cfg"),
		file("cfg/sourcemod/aot.cfg"),
	];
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
	];
	for (const name of (await readdir(join(scripting, "aot"))).sort()) {
		if (name.endsWith(".inc")) {
			files.push(file(`addons/sourcemod/scripting/aot/${name}`));
		}
	}
	return files;
}

/** The release's own files: the README (install, settings, the API) and the license. */
export const aotDocs: AotFile[] = [file("README.md"), file("LICENSE")];

export const aotScripting = scripting;
