// Every hand-written source file stays under MAX_LINES lines, so the plugin
// stays split by responsibility rather than growing one long file.
//
//   bun tools/check-lines.ts                  the files staged for commit (as staged)
//   bun tools/check-lines.ts --paths <file..> these files (working tree)
//
// The pre-commit hook (.githooks/pre-commit, turned on by `bun run hooks`)
// runs the first form; tools/ci.ts runs the second on every source file.
// Mission files, the upstream templates, lock files, license texts,
// generated data, tables of texts and binary files (pictures, models, fonts) are not code, and are skipped.
import { spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";

export const MAX_LINES = 500;

const SKIP = [
	/^assets\//,
	/^scripts\/population\//,
	/\.(pop|smx|zip)$/,
	/(^|\/)bun\.lockb?$/,
	// License texts, copied as they are.
	/(^|\/)LICENSE[^/]*$/,
	// Written by tools: the mission list (tools/mission-catalog.ts) and JSON data.
	/^addons\/sourcemod\/configs\/aot\/missions\.cfg$/,
	/\.json$/,
	// The plugin's texts: a table with four or five lines for each one.
	/^addons\/sourcemod\/translations\//,
];

export type Over = { lines: number; path: string };

/** True for a path the line limit does not apply to. */
export function skipped(path: string): boolean {
	return SKIP.some((pattern) => pattern.test(path.replaceAll("\\", "/")));
}

/** The number of lines in a text, the last one with or without its newline. */
export function lineCount(text: string): number {
	if (text.length === 0) return 0;
	return text.split("\n").length - (text.endsWith("\n") ? 1 : 0);
}

/** A file with a NUL byte is binary (git's own test), so it has no lines to count. */
function isBinary(bytes: Uint8Array): boolean {
	return bytes.includes(0);
}

/** The files over the limit, each read by `read` (null: gone, nothing to check). */
export function overLimit(paths: readonly string[], read: (path: string) => Uint8Array | null): Over[] {
	const over: Over[] = [];
	for (const path of paths.map((entry) => entry.replaceAll("\\", "/"))) {
		if (skipped(path)) continue;
		const bytes = read(path);
		if (bytes === null || isBinary(bytes)) continue;
		const lines = lineCount(new TextDecoder().decode(bytes));
		if (lines > MAX_LINES) over.push({ lines, path });
	}
	return over;
}

/** The message for one file over the limit. */
export function overMessage(entry: Over): string {
	return `${entry.path}: ${entry.lines} lines (limit ${MAX_LINES}); split it by responsibility`;
}

function git(args: string[]) {
	return spawnSync("git", args, { encoding: "buffer", maxBuffer: 256 * 1024 * 1024 });
}

/** The paths staged for commit (added, copied, modified or renamed). */
function stagedFiles(): string[] {
	const result = git(["diff", "--cached", "--name-only", "-z", "--diff-filter=ACMR"]);
	if (result.status !== 0) {
		throw new Error(`git diff failed: ${result.stderr.toString()}`);
	}
	return result.stdout.toString("utf8").split("\0").filter(Boolean);
}

/** A file as it is staged, which is what the commit holds. */
function readStaged(path: string): Uint8Array | null {
	const result = git(["show", `:${path}`]);
	return result.status === 0 ? result.stdout : null;
}

function readWorkingTree(path: string): Uint8Array | null {
	return existsSync(path) ? readFileSync(path) : null;
}

if (import.meta.main) {
	const args = process.argv.slice(2);
	const over = args[0] === "--paths" ? overLimit(args.slice(1), readWorkingTree) : overLimit(stagedFiles(), readStaged);
	for (const entry of over) {
		console.error(overMessage(entry));
	}
	process.exitCode = over.length > 0 ? 1 : 0;
}
