// The Attack on Teufort build that CI runs (.github/workflows/build.yml and
// release.yml). It runs the same on a dev machine, so a red CI run can be
// repeated locally with one command:
//
//   bun tools/ci.ts [--tag v1.2.3] [--out dist]
//
// 1. Downloads the pinned SourceMod compilers once (tools/sourcemod.ts): the
//    oldest SourceMod AOT supports and the newest one the test servers run.
// 2. Compiles aot.sp with each, warnings as errors, and the plugins written
//    against the public API (the examples, the in-game check plugin and the
//    docs' API reference examples), so the API keeps building for the people
//    who use it.
// 3. Checks every source file (plugin, tools, site, docs) stays under the
//    line limit, and every map
//    file and the missions it lists (tools/check-maps.ts), for the shipped
//    maps and the example map pack, and that no Workshop map on AOT's list
//    is built into TF2 (tools/workshop-maps.ts), that the mission list
//    (addons/sourcemod/configs/aot/missions.cfg) matches the missions
//    (tools/mission-catalog.ts --check), that every mission of the
//    catalogue can run on every supported map, as far as its files show
//    (tools/mission-matrix.ts, the table in <out>/mission-matrix.csv), and
//    runs the reader's and the web's tests (bun test tools web).
// 4. With --tag: checks the tag names the version in aot.sp (AOT_VERSION).
// 5. Packages the release (tools/package.ts) with the aot.smx of the
//    oldest compiler, as <out>/aot-<version>.zip with a .sha256 next to it.
//    A plugin built by an older compiler loads on every newer SourceMod.
// 6. Writes the files for SourceMod's Updater plugin from that release
//    (tools/updater.ts) into <out>/updater, as the release workflow
//    publishes them.
//
// What a build cannot show, a wave running on a real server, is the in-game
// check: bun tools/host-check.ts --server <srcds folder>.

import { createHash } from "node:crypto";
import { mkdir, readFile, rm, writeFile } from "node:fs/promises";
import { join, relative, resolve } from "node:path";

import { aotExamplePack, aotExamplePlugins, aotScripting, aotSourceFiles, aotTestFiles, aotTestIncludes, aotVersion, repoRoot } from "./aot-files";
import { COMPILERS, type Compiler, compilePlugin, run } from "./sourcemod";

/** The hand-written code of the tools, the site and the docs, which keeps the same line limit. */
function webAndToolFiles(): string[] {
	// One scan per folder: Bun.Glob matches no file for a brace list of paths like "{tools,site/src}/**".
	const glob = new Bun.Glob("**/*.{ts,tsx,css,mjs}");
	return ["tools", "web", "site/src", "site/scripts", "docs/src", "docs/scripts"]
		.flatMap((folder) => [...glob.scanSync({ cwd: join(repoRoot, folder) })].map((path) => `${folder}/${path}`))
		.map((path) => path.replaceAll("\\", "/"))
		.filter((path) => !path.includes("/node_modules/") && !path.includes("/.sourcemod-ci/"));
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

async function compile(compiler: Compiler, output: string) {
	const log = await compilePlugin(compiler, "aot.sp", output);
	const size = /Code size:\s+(\d+)/.exec(log)?.[1] ?? "?";
	console.log(`aot.sp compiles with SourceMod ${compiler.version} (code ${size} bytes)`);
}

/** The examples and the test plugins only have to build; their .smx is not kept. */
async function compileTests(compiler: Compiler, out: string) {
	for (const test of [...aotExamplePlugins, ...aotTestFiles]) {
		const source = relative(aotScripting, test.from).replaceAll("\\", "/");
		const output = join(out, "test-build.smx");
		await compilePlugin(compiler, source, output);
		await rm(output, { force: true });
		console.log(`${source} compiles with SourceMod ${compiler.version}`);
	}
}

/**
 * The examples of the docs' API reference, written from aot.inc by
 * docs/scripts/plugin-api.ts as one plugin. Like the examples, it only has to build.
 */
async function compileApiSamples(compiler: Compiler, out: string) {
	const source = join(out, "plugin-api-samples.sp");
	process.stdout.write(run(process.execPath, ["docs/scripts/plugin-api.ts", "--samples", source]));
	const output = join(out, "test-build.smx");
	await compilePlugin(compiler, source, output);
	await rm(output, { force: true });
	await rm(source, { force: true });
	console.log(`the docs' API examples compile with SourceMod ${compiler.version}`);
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
		await compileTests(compiler, options.out);
		await compileApiSamples(compiler, options.out);
		smx.push(output);
	}

	const sources = [
		...[...(await aotSourceFiles()), ...aotTestFiles, ...aotTestIncludes].map((entry) => relative(repoRoot, entry.from).replaceAll("\\", "/")),
		...webAndToolFiles(),
	];
	run(process.execPath, ["tools/check-lines.ts", "--paths", ...sources]);
	console.log(`${sources.length} source files (plugin, tools, web, site and docs) are under the line limit`);
	process.stdout.write(run(process.execPath, ["tools/check-maps.ts", repoRoot, aotExamplePack]));
	process.stdout.write(run(process.execPath, ["tools/workshop-maps.ts"]));
	process.stdout.write(run(process.execPath, ["tools/mission-catalog.ts", "--check"]));
	process.stdout.write(run(process.execPath, ["tools/mission-matrix.ts", "--out", join(options.out, "mission-matrix.csv")]));
	run(process.execPath, ["test", "tools", "web"]);
	console.log("the tools' and web tests pass (bun test tools web: map files, BSP, agent tools, wave icons TF2 ships, fresh build, GitHub button)");

	const release = join(options.out, `aot-${version}`);
	process.stdout.write(run(process.execPath, ["tools/package.ts", "--smx", smx[0] as string, "--out", release, "--zip"]));
	const zip = `${release}.zip`;
	const sha = createHash("sha256")
		.update(await readFile(zip))
		.digest("hex");
	await writeFile(`${zip}.sha256`, `${sha}  aot-${version}.zip\n`);
	console.log(`release: ${relative(repoRoot, zip)} (sha256 ${sha})`);
	process.stdout.write(run(process.execPath, ["tools/updater.ts", "--release", release, "--out", join(options.out, "updater")]));
}

try {
	await main();
} catch (error) {
	console.error(error instanceof Error ? error.message : String(error));
	process.exitCode = 1;
}
