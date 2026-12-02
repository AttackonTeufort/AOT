// The Attack on Teufort build that CI runs (.github/workflows/build.yml and
// release.yml). It runs the same on a dev machine, so a red CI run can be
// repeated locally with one command:
//
//   bun tools/ci.ts [--tag v1.2.3] [--out dist]
//
// 1. Downloads the pinned SourceMod compilers once (cached in
//    tools/.sourcemod-ci/<version>): the oldest SourceMod AOT supports and
//    the newest one the test servers run.
// 2. Compiles aot.sp with each, warnings as errors.
// 3. Checks every AOT source file stays under the line limit.
// 4. With --tag: checks the tag names the version in aot.sp (AOT_VERSION).
// 5. Packages the release (tools/package.ts) with the aot.smx of the
//    oldest compiler, as <out>/aot-<version>.zip with a .sha256 next to it.
//    A plugin built by an older compiler loads on every newer SourceMod.

import { spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import { existsSync } from "node:fs";
import { mkdir, readFile, rm, writeFile } from "node:fs/promises";
import { join, relative, resolve } from "node:path";

import { aotScripting, aotSourceFiles, repoRoot } from "./aot-files";

/** The compilers AOT is built with; the first one builds the release. */
const COMPILERS = [
	{ version: "1.12.0.7264", file: "1.12.0-git7264" },
	{ version: "1.13.0.7498", file: "1.13.0-git7498" },
] as const;

const cache = join(repoRoot, "tools/.sourcemod-ci");

function run(command: string, args: string[], cwd = repoRoot) {
	const result = spawnSync(command, args, { cwd, encoding: "utf8" });
	if (result.status !== 0) {
		// A command that could not start has no output, so name the cause.
		const output = `${result.stdout ?? ""}${result.stderr ?? ""}` || (result.error?.message ?? "no output");
		throw new Error(`${command} ${args.join(" ")} failed:\n${output}`);
	}
	return result.stdout ?? "";
}

function readArgs(argv: readonly string[]) {
	const options = { out: join(repoRoot, "dist"), tag: "" };
	for (let index = 0; index < argv.length; index++) {
		const name = argv[index];
		const value = argv[++index];
		if (value === undefined) {
			throw new Error(`${name} needs a value`);
		}
		if (name === "--tag") options.tag = value;
		else if (name === "--out") options.out = resolve(value);
		else throw new Error(`unknown option ${name}`);
	}
	return options;
}

/** The scripting folder of a SourceMod release, downloaded the first time. */
async function compilerFolder(compiler: (typeof COMPILERS)[number]): Promise<string> {
	const folder = join(cache, compiler.version);
	const scripting = join(folder, "addons/sourcemod/scripting");
	if (existsSync(join(scripting, "include/sourcemod.inc"))) {
		return scripting;
	}
	const windows = process.platform === "win32";
	const asset = `sourcemod-${compiler.file}-${windows ? "windows.zip" : "linux.tar.gz"}`;
	const url = `https://github.com/alliedmodders/sourcemod/releases/download/${compiler.version}/${asset}`;
	const response = await fetch(url);
	if (!response.ok) {
		throw new Error(`download failed (${response.status}): ${url}`);
	}
	await rm(folder, { force: true, recursive: true });
	await mkdir(folder, { recursive: true });
	const archive = join(folder, asset);
	await writeFile(archive, new Uint8Array(await response.arrayBuffer()));
	// Windows' own tar (bsdtar) reads zip files; a GNU tar first in PATH
	// (Git Bash) cannot, so it is named in full.
	const tar = windows ? join(process.env.SystemRoot ?? "C:\\Windows", "System32", "tar.exe") : "tar";
	run(tar, ["-x", "-f", archive, "-C", folder, "addons/sourcemod/scripting"]);
	await rm(archive);
	if (!windows) {
		run("chmod", ["+x", join(scripting, "spcomp"), join(scripting, "spcomp64")]);
	}
	return scripting;
}

function spcompIn(scripting: string): string {
	const names = process.platform === "win32" ? ["spcomp64.exe", "spcomp.exe"] : ["spcomp64", "spcomp"];
	const found = names.map((name) => join(scripting, name)).find((path) => existsSync(path));
	if (!found) {
		throw new Error(`no spcomp in ${scripting}`);
	}
	return found;
}

async function compile(compiler: (typeof COMPILERS)[number], output: string) {
	const scripting = await compilerFolder(compiler);
	// -E: a warning fails the build, so none reach a release.
	const log = run(
		spcompIn(scripting),
		["aot.sp", "-E", "-i", "include", "-i", join(scripting, "include"), "-o", output],
		aotScripting
	);
	const size = /Code size:\s+(\d+)/.exec(log)?.[1] ?? "?";
	console.log(`aot.sp compiles with SourceMod ${compiler.version} (code ${size} bytes)`);
}

async function aotVersion(): Promise<string> {
	const source = await readFile(join(aotScripting, "aot.sp"), "utf8");
	const version = /#define\s+AOT_VERSION\s+"([^"]+)"/.exec(source)?.[1];
	if (!version) {
		throw new Error("aot.sp has no AOT_VERSION");
	}
	return version;
}

async function main() {
	const options = readArgs(process.argv.slice(2));
	const version = await aotVersion();
	if (options.tag && options.tag !== `v${version}`) {
		throw new Error(`tag ${options.tag} does not match AOT_VERSION ${version} in aot.sp (expected v${version})`);
	}

	await mkdir(options.out, { recursive: true });
	const smx: string[] = [];
	for (const compiler of COMPILERS) {
		const output = join(options.out, `aot-${compiler.version}.smx`);
		await compile(compiler, output);
		smx.push(output);
	}

	const sources = (await aotSourceFiles()).map((entry) => relative(repoRoot, entry.from).replaceAll("\\", "/"));
	run(process.execPath, ["tools/check-lines.ts", "--paths", ...sources]);
	console.log(`${sources.length} AOT source files are under the line limit`);

	const release = join(options.out, `aot-${version}`);
	run(process.execPath, ["tools/package.ts", "--smx", smx[0] as string, "--out", release, "--zip"]);
	const zip = `${release}.zip`;
	const sha = createHash("sha256")
		.update(await readFile(zip))
		.digest("hex");
	await writeFile(`${zip}.sha256`, `${sha}  aot-${version}.zip\n`);
	console.log(`release: ${relative(repoRoot, zip)} (sha256 ${sha})`);
}

try {
	await main();
} catch (error) {
	console.error(error instanceof Error ? error.message : String(error));
	process.exitCode = 1;
}
