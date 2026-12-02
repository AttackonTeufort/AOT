// Every hand-written source file stays under MAX_LINES lines, so the plugin
// stays split by responsibility rather than growing one long file.
//
//   bun tools/check-lines.ts                  the files staged for commit
//   bun tools/check-lines.ts --paths <file..> these files (working tree)
//
// Mission files and the upstream templates are data, not code, and are skipped.
import { spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";

const MAX_LINES = 500;
const SKIP = [/^assets\//, /^scripts\/population\//, /\.(pop|smx|zip)$/, /(^|\/)bun\.lockb?$/];

function stagedFiles(): string[] {
	const result = spawnSync("git", ["diff", "--cached", "--name-only", "--diff-filter=ACMR"], { encoding: "utf8" });
	if (result.status !== 0) {
		throw new Error(`git diff failed: ${result.stderr}`);
	}
	return result.stdout.split("\n").filter(Boolean);
}

function lineCount(path: string): number {
	const text = readFileSync(path, "utf8");
	if (text.length === 0) return 0;
	return text.split("\n").length - (text.endsWith("\n") ? 1 : 0);
}

const args = process.argv.slice(2);
const paths = args[0] === "--paths" ? args.slice(1) : stagedFiles();
const over = paths
	.map((path) => path.replaceAll("\\", "/"))
	.filter((path) => !SKIP.some((pattern) => pattern.test(path)) && existsSync(path))
	.map((path) => ({ path, lines: lineCount(path) }))
	.filter((entry) => entry.lines > MAX_LINES);

for (const entry of over) {
	console.error(`${entry.path}: ${entry.lines} lines (limit ${MAX_LINES}); split it by responsibility`);
}
process.exitCode = over.length > 0 ? 1 : 0;
