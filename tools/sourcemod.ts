// The SourceMod compilers AOT is built with, downloaded once into
// tools/.sourcemod-ci/<version>, and how a plugin is compiled with one.
// Used by tools/ci.ts (the build) and tools/host-check.ts (the in-game check).

import { spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { rm, writeFile } from "node:fs/promises";
import { join } from "node:path";

import { aotScripting, repoRoot } from "./aot-files";
import { replaceFolder } from "./atomic-write";
import { buildCommit } from "./build-commit";
import { fetchWithRetry } from "./fetch-retry";

/**
 * The oldest SourceMod AOT supports and the newest one the test servers run.
 * The first one builds the release: a plugin built by an older compiler loads
 * on every newer SourceMod.
 */
export const COMPILERS = [
	{ version: "1.12.0.7264", file: "1.12.0-git7264" },
	{ version: "1.13.0.7498", file: "1.13.0-git7498" },
] as const;

export type Compiler = (typeof COMPILERS)[number];

const cache = join(repoRoot, "tools/.sourcemod-ci");

/** Runs a command and returns its output; a failure throws with the output. */
export function run(command: string, args: string[], cwd = repoRoot): string {
	const result = spawnSync(command, args, { cwd, encoding: "utf8" });
	if (result.status !== 0) {
		// A command that could not start has no output, so name the cause.
		const output = `${result.stdout ?? ""}${result.stderr ?? ""}` || (result.error?.message ?? "no output");
		throw new Error(`${command} ${args.join(" ")} failed:\n${output}`);
	}
	return result.stdout ?? "";
}

/**
 * Windows' own tar (bsdtar) reads and writes zip files; a GNU tar first in
 * PATH (Git Bash) cannot, so it is named in full.
 */
export const windowsTar = join(process.env.SystemRoot ?? "C:\\Windows", "System32", "tar.exe");

/** The scripting folder of a SourceMod release, downloaded the first time. */
async function compilerFolder(compiler: Compiler): Promise<string> {
	const folder = join(cache, compiler.version);
	const scripting = join(folder, "addons/sourcemod/scripting");
	if (existsSync(join(scripting, "include/sourcemod.inc"))) {
		return scripting;
	}
	const windows = process.platform === "win32";
	const asset = `sourcemod-${compiler.file}-${windows ? "windows.zip" : "linux.tar.gz"}`;
	const url = `https://github.com/alliedmodders/sourcemod/releases/download/${compiler.version}/${asset}`;
	// A slow or busy GitHub is asked again; the whole download has 2 minutes.
	const response = await fetchWithRetry(url, {}, { timeoutMs: 120_000 });
	if (!response.ok) {
		throw new Error(`download failed (${response.status}): ${url}`);
	}
	const bytes = new Uint8Array(await response.arrayBuffer());
	// Unpacked next to the cache and moved in when complete: a failed unpack
	// leaves no folder that the check above would take for a finished one.
	await replaceFolder(folder, async (staging) => {
		const archive = join(staging, asset);
		await writeFile(archive, bytes);
		run(windows ? windowsTar : "tar", ["-x", "-f", archive, "-C", staging, "addons/sourcemod/scripting"]);
		await rm(archive);
		const unpacked = join(staging, "addons/sourcemod/scripting");
		if (!windows) {
			run("chmod", ["+x", join(unpacked, "spcomp"), join(unpacked, "spcomp64")]);
		}
		if (!existsSync(join(unpacked, "include/sourcemod.inc"))) {
			throw new Error(`${asset} has no addons/sourcemod/scripting/include/sourcemod.inc`);
		}
	});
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

/**
 * The build stamp aot.sp reports (aot/version.inc: sm_version, aot_build) as
 * spcomp macros: the commit (tools/build-commit.ts) and the day of the build
 * in UTC. With no commit only the day, and the plugin says it is a local build.
 */
export function buildDefines(commit: string | null, now = new Date()): string[] {
	const day = now.toISOString().slice(0, 10);
	return [...(commit ? [`AOT_BUILD_COMMIT="${commit}"`] : []), `AOT_BUILD_DATE="${day}"`];
}

/**
 * Compiles a plugin of AOT's scripting folder (aot.sp, tests/aot_host_check.sp)
 * with AOT's and SourceMod's includes and the build stamp. -E: a warning fails
 * the build, so none reach a release. Returns the compiler's log.
 */
export async function compilePlugin(compiler: Compiler, source: string, output: string): Promise<string> {
	const scripting = await compilerFolder(compiler);
	return run(
		spcompIn(scripting),
		[source, "-E", "-i", "include", "-i", join(scripting, "include"), ...buildDefines(buildCommit()), "-o", output],
		aotScripting
	);
}
