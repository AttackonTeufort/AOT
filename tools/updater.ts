// Writes what SourceMod's Updater plugin (updater.smx) reads to keep an AOT
// server current: update.txt, Updater's update file, and every file it lists.
//
//   bun tools/updater.ts --release <dist/aot-x.y.z> --out <dir>
//       [--notes <changes.md>] [--previous <older release folder> --previous-version <x.y.z>]
//
// --release   the release folder tools/package.ts writes (tools/ci.ts keeps it).
// --out       the folder to write (emptied first). The release workflow
//             publishes it as the updater branch, served at UPDATE_URL.
// --notes     the version's CHANGELOG.md section: its summary and headlines
//             go to Updater's log on each server.
// --previous  that release unzipped: a server on --previous-version then
//             downloads only the files that changed (Updater's Patch list).
//
// Updater downloads <folder of update.txt>/<path> for a file listed as
// Path_SM/<path> (saved under addons/sourcemod/) or Path_Mod/<path> (saved
// under tf/), so the SourceMod files sit at plugins/, configs/ and scripting/
// and the game's at cfg/ and scripts/. It writes over the files listed and
// never deletes one. Not listed: cfg/sourcemod/aot.cfg, the server owner's
// settings (AOT runs new settings at their defaults), and the README and
// licenses (aotDocs).
// "Plugin" files are always downloaded, "Source" files (scripting/) only with
// sm_updater 3.

import { createHash } from "node:crypto";
import { existsSync } from "node:fs";
import { copyFile, mkdir, readFile, rm, writeFile } from "node:fs/promises";
import { dirname, join, resolve } from "node:path";

import { aotVersion, isAotDoc } from "./aot-files";

export const UPDATE_URL = "https://raw.githubusercontent.com/AttackonTeufort/AOT/updater/update.txt";
const RELEASES = "https://github.com/AttackonTeufort/AOT/releases/tag";

/** Files of the release Updater leaves alone. */
const keeps = (to: string) => to === "cfg/sourcemod/aot.cfg" || isAotDoc(to);

/** One file Updater keeps current. */
export type UpdaterFile = { kind: "Plugin" | "Source"; listed: string; url: string; to: string };

/** How Updater lists, fetches and saves a release file (its path under tf/), or null for one it leaves alone. */
export function updaterFile(to: string): UpdaterFile | null {
	if (keeps(to)) {
		return null;
	}
	const sm = "addons/sourcemod/";
	const url = to.startsWith(sm) ? to.slice(sm.length) : to;
	const listed = to.startsWith(sm) ? `Path_SM/${url}` : `Path_Mod/${url}`;
	// Updater keeps each path in 16 parts of 63 characters and a URL in 255.
	const parts = listed.split("/");
	if (parts.length > 16 || parts.some((part) => part.length > 63) || `${dirname(UPDATE_URL)}/${url}`.length > 255) {
		throw new Error(`${to}: too long a path for Updater`);
	}
	return { kind: url.startsWith("scripting/") ? "Source" : "Plugin", listed, url, to };
}

/** Updater's log lines from a CHANGELOG.md section: the summary and each headline, as plain text. */
export function updaterNotes(version: string, markdown: string): string[] {
	const plain = (text: string) =>
		text
			.replace(/\*\*|`/g, "")
			.replace(/\[([^\]]*)\]\([^)]*\)/g, "$1")
			.replace(/["\\]/g, "'")
			.trim();
	const lines = markdown.split(/\r?\n/);
	const summary = lines.find((line) => line.trim() !== "" && !/^[#\-*]/.test(line.trim()));
	const heads = lines.flatMap((line) => {
		const head = /^[-*]\s+\*\*(.+?)\*\*/.exec(line.trim())?.[1];
		return head === undefined ? [] : [plain(head).replace(/\.$/, "")];
	});
	return [...(summary ? [plain(summary)] : []), ...heads, `Release notes: ${RELEASES}/v${version}`];
}

/** update.txt, in Updater's KeyValues format. */
export function updateFileText(options: {
	version: string;
	previous?: string;
	notes: readonly string[];
	files: readonly UpdaterFile[];
	patch?: readonly UpdaterFile[];
}): string {
	const entry = (indent: string, file: UpdaterFile) => `${indent}"${file.kind}"\t"${file.listed}"`;
	const sorted = (files: readonly UpdaterFile[]) =>
		[...files].sort((a, b) => (a.kind === b.kind ? a.listed.localeCompare(b.listed) : a.kind === "Plugin" ? -1 : 1));
	const out = ['"Updater"', "{", '\t"Information"', "\t{", '\t\t"Version"', "\t\t{", `\t\t\t"Latest"\t"${options.version}"`];
	if (options.previous) {
		out.push(`\t\t\t"Previous"\t"${options.previous}"`);
	}
	out.push("\t\t}");
	for (const note of options.notes) {
		out.push(`\t\t"Notes"\t"${note}"`);
	}
	out.push("\t}", '\t"Files"', "\t{");
	if (options.previous && options.patch && options.patch.length > 0) {
		out.push('\t\t"Patch"', "\t\t{", ...sorted(options.patch).map((file) => entry("\t\t\t", file)), "\t\t}");
	}
	out.push(...sorted(options.files).map((file) => entry("\t\t", file)), "\t}", "}", "");
	return out.join("\n");
}

/** Every file under a folder, as paths relative to it with forward slashes. */
function listFiles(root: string): string[] {
	return [...new Bun.Glob("**/*").scanSync({ cwd: root, dot: true })].map((path) => path.replaceAll("\\", "/")).sort();
}

async function sha256(path: string): Promise<string> {
	return createHash("sha256")
		.update(await readFile(path))
		.digest("hex");
}

function readArgs(argv: readonly string[]) {
	const options = { notes: "", out: "", previous: "", previousVersion: "", release: "" };
	for (let index = 0; index < argv.length; index++) {
		const name = argv[index];
		const value = argv[++index];
		if (value === undefined) throw new Error(`${name} needs a value`);
		if (name === "--release") options.release = resolve(value);
		else if (name === "--out") options.out = resolve(value);
		else if (name === "--notes") options.notes = resolve(value);
		else if (name === "--previous") options.previous = resolve(value);
		else if (name === "--previous-version") options.previousVersion = value;
		else throw new Error(`unknown option ${name}`);
	}
	if (!options.release || !options.out) throw new Error("usage: bun tools/updater.ts --release <folder> --out <folder>");
	if (Boolean(options.previous) !== Boolean(options.previousVersion)) throw new Error("--previous and --previous-version go together");
	return options;
}

async function main() {
	const options = readArgs(process.argv.slice(2));
	const version = await aotVersion();
	const files = listFiles(options.release).flatMap((to) => updaterFile(to) ?? []);
	if (!files.some((file) => file.listed === "Path_SM/plugins/aot.smx")) {
		throw new Error(`${options.release} has no addons/sourcemod/plugins/aot.smx`);
	}
	const patch: UpdaterFile[] = [];
	for (const file of options.previous ? files : []) {
		const before = join(options.previous, file.to);
		if (!existsSync(before) || (await sha256(before)) !== (await sha256(join(options.release, file.to)))) {
			patch.push(file);
		}
	}

	await rm(options.out, { force: true, recursive: true });
	for (const file of files) {
		const target = join(options.out, file.url);
		await mkdir(dirname(target), { recursive: true });
		await copyFile(join(options.release, file.to), target);
	}
	const notes = updaterNotes(version, options.notes ? await readFile(options.notes, "utf8") : "");
	const previous = options.previousVersion || undefined;
	await writeFile(join(options.out, "update.txt"), updateFileText({ version, previous, notes, files, patch }));
	// Served as they are: no line ending changes in git.
	await writeFile(join(options.out, ".gitattributes"), "* -text\n");
	await writeFile(
		join(options.out, "README.md"),
		`# Attack on Teufort ${version} for Updater\n\nWritten by the release workflow (tools/updater.ts); do not edit. Servers with SourceMod's Updater plugin read update.txt: ${UPDATE_URL}\n`
	);
	const sources = files.filter((file) => file.kind === "Source").length;
	const patchNote = previous ? `, ${patch.length} changed since ${previous}` : "";
	console.log(`Updater files in ${options.out}: ${files.length} files (${sources} source)${patchNote}`);
}

if (import.meta.main) {
	try {
		await main();
	} catch (error) {
		console.error(error instanceof Error ? error.message : String(error));
		process.exitCode = 1;
	}
}
