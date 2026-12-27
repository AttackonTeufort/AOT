// The line limit (tools/check-lines.ts) and the pre-commit hook that runs it
// (.githooks/pre-commit): what counts, what is skipped, and a commit in a
// throwaway repository that the hook refuses or lets through.
//
//   bun test tools

import { afterAll, describe, expect, test } from "bun:test";
import { spawnSync } from "node:child_process";
import { chmodSync, copyFileSync, mkdirSync, mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";

import { repoRoot } from "./aot-files";
import { lineCount, MAX_LINES, overLimit, overMessage, skipped } from "./check-lines";

const lines = (count: number) => Array.from({ length: count }, (_, index) => `const line${index} = ${index};`).join("\n") + "\n";
const bytes = (text: string) => new TextEncoder().encode(text);

describe("the line limit", () => {
	test("counts lines with or without a newline at the end", () => {
		expect(lineCount("")).toBe(0);
		expect(lineCount("one")).toBe(1);
		expect(lineCount("one\n")).toBe(1);
		expect(lineCount("one\ntwo")).toBe(2);
		expect(lineCount("one\r\ntwo\r\n")).toBe(2);
	});

	test("skips missions, upstream templates, builds, lock files, license texts, tables of texts and generated data", () => {
		for (const path of [
			"assets/_popfiles/popfiles/robot_custom.pop",
			"assets/anything/big.ts",
			"scripts/population/int_big_apple_barricade.pop",
			"examples/map-pack/scripts/population/norm_first_contact.pop",
			"dist/aot.smx",
			"dist/aot-1.2.0.zip",
			"site/bun.lock",
			"docs\\bun.lock",
			"LICENSE",
			"LICENSE-CONTENT.md",
			"addons/sourcemod/configs/aot/missions.cfg",
			"addons/sourcemod/translations/de/aot.phrases.txt",
			"site/src/data/workshop-maps.json",
		]) {
			expect(skipped(path)).toBe(true);
		}
		for (const path of ["tools/ci.ts", "addons/sourcemod/scripting/aot.sp", "site/src/styles/base.css", "docs/content/docs/maps.mdx"]) {
			expect(skipped(path)).toBe(false);
		}
	});

	test(`names each file over ${MAX_LINES} lines, and only those`, () => {
		const files = new Map<string, Uint8Array>([
			["tools/long.ts", bytes(lines(MAX_LINES + 1))],
			["tools/limit.ts", bytes(lines(MAX_LINES))],
			["assets/long.ts", bytes(lines(MAX_LINES + 100))],
			["site/public/picture.webp", new Uint8Array([82, 73, 70, 70, 0, ...bytes("\n".repeat(MAX_LINES + 1))])],
		]);
		const over = overLimit([...files.keys(), "tools/deleted.ts"], (path) => files.get(path) ?? null);
		expect(over).toEqual([{ lines: MAX_LINES + 1, path: "tools/long.ts" }]);
		expect(overMessage(over[0] as { lines: number; path: string })).toBe(`tools/long.ts: ${MAX_LINES + 1} lines (limit ${MAX_LINES}); split it by responsibility`);
	});
});

describe("the pre-commit hook", () => {
	const repo = mkdtempSync(join(tmpdir(), "aot-check-lines-"));
	afterAll(() => rmSync(repo, { force: true, recursive: true }));

	const git = (...args: string[]) =>
		spawnSync("git", ["-c", "user.name=AOT test", "-c", "user.email=test@example.invalid", "-c", "commit.gpgsign=false", ...args], { cwd: repo, encoding: "utf8" });
	const put = (path: string, text: string) => {
		mkdirSync(dirname(join(repo, path)), { recursive: true });
		writeFileSync(join(repo, path), text);
	};

	// The hook and the tool as a checkout has them, with the hook turned on the way `bun run hooks` does it.
	git("init", "-q");
	for (const path of [".githooks/pre-commit", "tools/check-lines.ts"]) {
		mkdirSync(dirname(join(repo, path)), { recursive: true });
		copyFileSync(join(repoRoot, path), join(repo, path));
	}
	chmodSync(join(repo, ".githooks/pre-commit"), 0o755);
	git("config", "core.hooksPath", ".githooks");

	test(`refuses a commit that stages a file over ${MAX_LINES} lines, with the tool's message`, () => {
		put("tools/long.ts", lines(MAX_LINES + 1));
		git("add", "tools/long.ts");
		const commit = git("commit", "-q", "-m", "long");
		expect(commit.status).not.toBe(0);
		expect(commit.stderr).toContain(`tools/long.ts: ${MAX_LINES + 1} lines (limit ${MAX_LINES}); split it by responsibility`);
		git("rm", "-q", "--cached", "tools/long.ts");
	});

	test("lets a commit through when every staged file is under the limit", () => {
		put("tools/short.ts", lines(400));
		git("add", "tools/short.ts");
		expect(git("commit", "-q", "-m", "short").status).toBe(0);
	});

	test("skips missions, upstream templates and lock files", () => {
		put("assets/_popfiles/long.ts", lines(MAX_LINES + 1));
		put("scripts/population/long.pop", lines(MAX_LINES + 1));
		put("site/bun.lock", lines(MAX_LINES + 1));
		git("add", "assets", "scripts", "site");
		expect(git("commit", "-q", "-m", "data").status).toBe(0);
	});

	test("checks the file as staged, not as it is in the working tree", () => {
		put("tools/short.ts", lines(MAX_LINES + 1));
		git("add", "tools/short.ts");
		put("tools/short.ts", lines(10));
		const commit = git("commit", "-q", "-m", "staged long");
		expect(commit.status).not.toBe(0);
		expect(commit.stderr).toContain("tools/short.ts");
	});
});
