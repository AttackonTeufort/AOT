// Puts files on a test server for the in-game check (tools/host-check.ts) and
// takes them off again, so the server is left as it was found.
//
// Everything the check changes is written to <server>/_aot_host_check_hold
// before the first change: the files it adds, the files it overwrites (kept
// in the hold folder), the plugins it moves aside and the server's own
// console.log. A check that was cut off (a closed terminal, a reboot) is
// undone from that folder with `bun tools/host-check.ts --server <folder> --restore`.

import { existsSync } from "node:fs";
import { copyFile, mkdir, readdir, readFile, rename, rm, rmdir, writeFile } from "node:fs/promises";
import { dirname, join } from "node:path";

import type { AotFile } from "./aot-files";

type Manifest = {
	/** Files the check adds, relative to tf/. */
	added: string[];
	/** Folders that did not exist before, relative to tf/. */
	newDirs: string[];
	/** Files the check replaces, relative to tf/; the originals are in overwritten/. */
	overwritten: string[];
	/** The server had a console.log of its own. */
	hadConsoleLog: boolean;
};

const HOLD = "_aot_host_check_hold";
const PLUGINS = "addons/sourcemod/plugins";

export const holdFolder = (server: string) => join(server, HOLD);

/** The folders of a path under tf/ that do not exist yet, nearest to tf/ first. */
function missingFolders(tf: string, to: string): string[] {
	const missing: string[] = [];
	for (let folder = dirname(to); folder !== "." && folder !== ""; folder = dirname(folder)) {
		if (!existsSync(join(tf, folder))) {
			missing.unshift(folder);
		}
	}
	return missing;
}

/**
 * Installs the files. With alone, every plugin the server has is moved aside
 * first, so the check shows AOT running with nothing else.
 */
export async function installForCheck(server: string, files: AotFile[], alone: boolean): Promise<void> {
	const tf = join(server, "tf");
	const hold = holdFolder(server);
	if (!existsSync(join(tf, PLUGINS))) {
		throw new Error(`${server} has no SourceMod (tf/${PLUGINS} is missing)`);
	}
	if (existsSync(hold)) {
		throw new Error(`${hold} exists: an earlier check was not undone (run with --restore)`);
	}
	const manifest: Manifest = {
		added: [],
		hadConsoleLog: existsSync(join(tf, "console.log")),
		newDirs: [],
		overwritten: [],
	};
	const newDirs = new Set<string>();
	for (const { to } of files) {
		if (existsSync(join(tf, to))) {
			manifest.overwritten.push(to);
			continue;
		}
		manifest.added.push(to);
		for (const folder of missingFolders(tf, to)) {
			newDirs.add(folder);
		}
	}
	manifest.newDirs = [...newDirs];
	await mkdir(join(hold, "plugins"), { recursive: true });
	await writeFile(join(hold, "manifest.json"), JSON.stringify(manifest, null, "\t"));

	for (const to of manifest.overwritten) {
		const backup = join(hold, "overwritten", to);
		await mkdir(dirname(backup), { recursive: true });
		await copyFile(join(tf, to), backup);
	}
	if (alone) {
		const installed = new Set(files.map((entry) => entry.to));
		for (const name of await readdir(join(tf, PLUGINS))) {
			if (name.endsWith(".smx") && !installed.has(`${PLUGINS}/${name}`)) {
				await rename(join(tf, PLUGINS, name), join(hold, "plugins", name));
			}
		}
	}
	if (manifest.hadConsoleLog) {
		await rename(join(tf, "console.log"), join(hold, "console.log"));
	}
	for (const { from, to } of files) {
		await mkdir(dirname(join(tf, to)), { recursive: true });
		await copyFile(from, join(tf, to));
	}
}

/** Undoes installForCheck. False when the server has nothing to undo. */
export async function restoreServer(server: string): Promise<boolean> {
	const tf = join(server, "tf");
	const hold = holdFolder(server);
	if (!existsSync(hold)) {
		return false;
	}
	const manifest = JSON.parse(await readFile(join(hold, "manifest.json"), "utf8")) as Manifest;
	for (const to of manifest.added) {
		await rm(join(tf, to), { force: true });
	}
	for (const to of manifest.overwritten) {
		// No backup means the check stopped before it touched this file.
		const backup = join(hold, "overwritten", to);
		if (existsSync(backup)) {
			await copyFile(backup, join(tf, to));
		}
	}
	for (const name of await readdir(join(hold, "plugins"))) {
		await rename(join(hold, "plugins", name), join(tf, PLUGINS, name));
	}
	// The run's console.log goes; the server's own comes back. When the
	// server's own was never moved aside, the one in tf/ is still it.
	const ownLog = join(hold, "console.log");
	if (!manifest.hadConsoleLog || existsSync(ownLog)) {
		await rm(join(tf, "console.log"), { force: true });
	}
	if (existsSync(ownLog)) {
		await rename(ownLog, join(tf, "console.log"));
	}
	// Deepest first; a folder something else has used since stays.
	for (const folder of [...manifest.newDirs].sort((a, b) => b.length - a.length)) {
		await rmdir(join(tf, folder)).catch(() => undefined);
	}
	await rm(hold, { force: true, recursive: true });
	return true;
}
