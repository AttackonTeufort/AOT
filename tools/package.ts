// Builds the Attack on Teufort release: everything a server owner needs to run
// AOT on a plain TF2 server with SourceMod.
//
//   bun tools/package.ts [--smx <aot.smx>] [--spcomp <spcomp>] [--out <dir>] [--zip]
//
// --smx     an aot.smx built already; otherwise aot.sp is compiled here with
//           --spcomp (default $SPCOMP) and the stock includes next to it.
// --out     the release folder, default dist/aot (emptied first).
// --zip     also writes <out>.zip.
//
// Layout, as on the server under tf/ (the file list is tools/aot-files.ts):
//   addons/sourcemod/plugins/aot.smx
//   addons/sourcemod/gamedata/aot.games.txt
//   addons/sourcemod/translations/aot.phrases.txt and <language>/aot.phrases.txt
//   addons/sourcemod/configs/aot/maps/<map>.ini
//   addons/sourcemod/configs/aot/missions.cfg (tools/mission-catalog.ts)
//   addons/sourcemod/scripting/aot.sp, aot/*.inc, include/aot.inc, include/aot_popfiles.inc
//   addons/sourcemod/scripting/examples/*.sp
//   cfg/sourcemod/aot.cfg
//   cfg/aot_workshop_maps.cfg, cfg/mapcycle_aot_workshop.txt
//   scripts/population/<the missions and their #base files>
//   README.md, LICENSE, LICENSE-CONTENT.md, THIRD_PARTY.md
// AOT needs no extension beyond SourceMod's own (SDKTools, SDKHooks, TF2 Tools,
// DHooks), so the release has none.

import { spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { copyFile, mkdir, rm } from "node:fs/promises";
import { dirname, join, resolve } from "node:path";

import { aotDocs, aotRuntimeFiles, aotScripting, aotSourceFiles, repoRoot } from "./aot-files";
import { windowsTar } from "./sourcemod";

function readArgs(argv: readonly string[]) {
	const options = { out: join(repoRoot, "dist/aot"), smx: "", spcomp: process.env.SPCOMP ?? "", zip: false };
	for (let index = 0; index < argv.length; index++) {
		const name = argv[index];
		if (name === "--zip") {
			options.zip = true;
			continue;
		}
		const value = argv[++index];
		if (value === undefined) {
			throw new Error(`${name} needs a value`);
		}
		if (name === "--smx") options.smx = resolve(value);
		else if (name === "--spcomp") options.spcomp = resolve(value);
		else if (name === "--out") options.out = resolve(value);
		else throw new Error(`unknown option ${name}`);
	}
	return options;
}

function compile(spcomp: string, output: string) {
	if (!spcomp || !existsSync(spcomp)) {
		throw new Error("no spcomp: pass --smx <aot.smx> or --spcomp <path> (or run bun tools/ci.ts)");
	}
	const result = spawnSync(
		spcomp,
		["aot.sp", "-i", join(dirname(spcomp), "include"), "-i", "include", "-o", output],
		{ cwd: aotScripting, encoding: "utf8" }
	);
	if (result.status !== 0 || !existsSync(output)) {
		throw new Error(`aot.sp did not compile:\n${result.stdout ?? ""}${result.stderr ?? ""}`);
	}
}

function zip(folder: string) {
	const target = `${folder}.zip`;
	// Windows' own tar is bsdtar, which writes a zip with -a (a GNU tar first
	// in PATH, as in Git Bash, cannot). Elsewhere the zip tool does it.
	const result =
		process.platform === "win32"
			? spawnSync(windowsTar, ["-a", "-c", "-f", target, "-C", folder, "."], { encoding: "utf8" })
			: spawnSync("zip", ["-r", "-q", target, "."], { cwd: folder, encoding: "utf8" });
	if (result.status !== 0) {
		// A missing tool gives no exit status and no stderr, only result.error.
		throw new Error(`zip failed: ${result.error?.message ?? result.stderr}`);
	}
	return target;
}

async function main() {
	const options = readArgs(process.argv.slice(2));
	await rm(options.out, { force: true, recursive: true });
	await mkdir(options.out, { recursive: true });

	const smx = join(options.out, "addons/sourcemod/plugins/aot.smx");
	await mkdir(dirname(smx), { recursive: true });
	if (options.smx) {
		await copyFile(options.smx, smx);
	} else {
		compile(options.spcomp, smx);
	}

	const runtime = await aotRuntimeFiles();
	const files = [...runtime, ...(await aotSourceFiles()), ...aotDocs];
	for (const { from, to } of files) {
		const target = join(options.out, to);
		await mkdir(dirname(target), { recursive: true });
		await copyFile(from, target);
	}
	const popfiles = runtime.filter((entry) => entry.to.startsWith("scripts/population/")).length;
	console.log(`AOT release in ${options.out}: aot.smx and ${files.length} files (${popfiles} population files)`);

	if (options.zip) {
		await rm(`${options.out}.zip`, { force: true });
		console.log(`zip: ${zip(options.out)}`);
	}
}

try {
	await main();
} catch (error) {
	console.error(error instanceof Error ? error.message : String(error));
	process.exitCode = 1;
}
