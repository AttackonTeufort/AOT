// The win check (#94): does a TF2 server stay up while ordinary bots win one
// round after another on a map? With an Attack on Teufort release, and with
// --none on the same server and map without AOT, to tell AOT's part from TF2's.
//
//   bun tools/win-check.ts --server <srcds folder> --map <map> (--release <zip or folder> | --none)
//       [--name <what to call the run>] [--nav <file>] [--out <folder>] [--port 27155]
//
// --server   a TF2 dedicated server with Metamod:Source and SourceMod, not
//            running; its own plugins are moved aside for the run.
// --nav      the map's navigation mesh, for a map that ships none
//            (host-check.ts keeps the one AOT made in <out>/navs).
// --out      where the run's console log goes, default dist/win-check.
//
// The plugin (addons/sourcemod/scripting/tests/aot_win_check.sp) makes RED and
// BLU win in turn; this tool prints one line, "pass", "FAIL" or, when the
// check could not run to its end for another reason, "none". A server that
// stops before the last win failed. Linux only: the sweep runs it there.

import { spawn } from "node:child_process";
import { existsSync } from "node:fs";
import { copyFile, mkdir, readdir, readFile, rm, stat } from "node:fs/promises";
import { join, resolve } from "node:path";

import type { AotFile } from "./aot-files";
import { installForCheck, restoreServer } from "./host-check-install";
import { COMPILERS, compilePlugin, run } from "./sourcemod";

/** Seconds a run gets: the server's start and map, then eight wins 40 s apart. */
const RUN_SECONDS = 900;

export type WinRun = { exit: string | null; text: string };

const NO_AOT = "no AOT";

/**
 * One run's line: did the server outlive every win? With AOT it also fails
 * when a side's list of exits is longer than the mesh: TF2 then reads past the
 * mesh's end (win-check.nut), which does not crash every time.
 */
export function winVerdict(name: string, map: string, { exit, text }: WinRun): string {
	const wins = [...text.matchAll(/\[WINCHECK\] WIN n=(\d+) team=(\w+) wave=(\d) red=(\d+) blu=(\d+)/g)];
	const meshes = [...text.matchAll(/\[WINCHECK\] MESH areas=(\d+) red_points=(\d+) red_exits=(\d+) blu_points=(\d+) blu_exits=(\d+)/g)];
	const won = [...text.matchAll(/\[WINCHECK\] WON /g)].length;
	const last = wins.at(-1);
	const mesh = meshes.at(-1);
	const counts = mesh
		? `; the mesh has ${mesh[1]} areas, RED ${mesh[2]} spawn points and ${mesh[3]} listed exits, BLU ${mesh[4]} and ${mesh[5]}`
		: "";
	const over = meshes.find((counted) => Math.max(Number(counted[3]), Number(counted[5])) > Number(counted[1]));
	if (/\[WINCHECK\] DONE /.test(text) && over && name !== NO_AOT) {
		return `FAIL  ${map}, ${name}: the server stayed up, but TF2's list of exits (RED ${over[3]}, BLU ${over[5]}) was longer than its mesh of ${over[1]} areas`;
	}
	if (/\[WINCHECK\] DONE /.test(text)) {
		return `${won > 0 ? "pass" : "none"}  ${map}, ${name}: the server stayed up through ${won} of ${wins.length} wins${counts}`;
	}
	if (exit !== null && last) {
		return `FAIL  ${map}, ${name}: the server crashed (${exit}) after win ${last[1]}, ${last[2]?.toUpperCase()}'s, with ${last[4]} RED and ${last[5]} BLU alive${counts}`;
	}
	return `none  ${map}, ${name}: ${exit === null ? "out of time" : `the server stopped (${exit}) before the first win`} after ${won} wins${counts}`;
}

async function filesUnder(folder: string, prefix = ""): Promise<string[]> {
	const found: string[] = [];
	for (const entry of await readdir(join(folder, prefix), { withFileTypes: true })) {
		const path = prefix ? `${prefix}/${entry.name}` : entry.name;
		if (entry.isDirectory()) found.push(...(await filesUnder(folder, path)));
		else found.push(path);
	}
	return found;
}

/** A release's files, from its folder or its zip. */
export async function releaseFiles(release: string, out: string): Promise<AotFile[]> {
	let folder = release;
	if (!(await stat(release)).isDirectory()) {
		folder = join(out, "win-release");
		await rm(folder, { force: true, recursive: true });
		await mkdir(folder, { recursive: true });
		run("unzip", ["-q", release, "-d", folder]);
	}
	const paths = (await filesUnder(folder)).filter((path) => path !== "README.md" && path !== "LICENSE");
	return paths.map((path) => ({ from: join(folder, path), to: path }));
}

/** Runs the server until the plugin is done, the server stops or time is up. */
async function play(server: string, port: number, map: string): Promise<WinRun> {
	const args = ["-game", "tf", "-console", "-condebug", "-port", String(port), "+ip", "127.0.0.1"];
	args.push("+maxplayers", "32", "+sv_lan", "1", "+tf_allow_server_hibernation", "0", "+map", map);
	const child = spawn(join(server, "srcds_run_64"), args, { cwd: server, stdio: "ignore" });
	let exit: string | null = null;
	child.on("exit", (code, signal) => {
		exit = signal ?? `exit code ${code}`;
	});
	child.on("error", (error) => {
		exit = error.message;
	});
	const log = join(server, "tf/console.log");
	const read = async () => (existsSync(log) ? await readFile(log, "utf8") : "");
	const deadline = Date.now() + RUN_SECONDS * 1000;
	let text = "";
	while (exit === null && Date.now() < deadline && !text.includes("[WINCHECK] DONE")) {
		await new Promise((done) => setTimeout(done, 2000));
		text = await read();
	}
	const ended = exit;
	if (ended === null) child.kill("SIGKILL");
	await new Promise((done) => setTimeout(done, 2000));
	return { exit: ended, text: await read() };
}

async function main(argv: readonly string[]): Promise<void> {
	const given = new Map<string, string>();
	for (let index = 0; index < argv.length; index++) {
		const name = argv[index] as string;
		given.set(name, name === "--none" ? "yes" : (argv[++index] ?? ""));
	}
	const map = given.get("--map");
	const release = given.get("--release");
	if (!given.get("--server") || !map || !(release || given.has("--none"))) {
		throw new Error("--server <srcds folder>, --map <map> and --release <zip or folder> or --none are required");
	}
	const server = resolve(given.get("--server") as string);
	const out = resolve(given.get("--out") ?? "dist/win-check");
	const name = given.get("--name") ?? (release ? "AOT" : NO_AOT);
	await mkdir(out, { recursive: true });
	const smx = join(out, "aot_win_check.smx");
	await compilePlugin(COMPILERS[0], "tests/aot_win_check.sp", smx);
	const files: AotFile[] = [
		...(release ? await releaseFiles(resolve(release), out) : []),
		{ from: smx, to: "addons/sourcemod/plugins/aot_win_check.smx" },
		{ from: join(import.meta.dir, "win-check.nut"), to: "scripts/vscripts/aot_win_check.nut" },
	];
	const nav = given.get("--nav");
	if (nav && existsSync(nav)) files.push({ from: resolve(nav), to: `maps/${map}.nav` });
	await installForCheck(server, files, true);
	let result: WinRun;
	try {
		result = await play(server, Number(given.get("--port") ?? 27155), map);
		await copyFile(join(server, "tf/console.log"), join(out, `win-${name.replace(/\W+/g, "-")}.log`)).catch(() => undefined);
	} finally {
		await restoreServer(server);
	}
	const line = winVerdict(name, map, result);
	console.log(line);
	if (line.startsWith("FAIL")) process.exitCode = 1;
}

if (import.meta.main) {
	await main(process.argv.slice(2)).catch((error) => {
		console.error(error instanceof Error ? error.message : String(error));
		process.exitCode = 2;
	});
}
