// The Windows steps of tools/goal-lane-win.sh (#71): the build, putting the
// release and a mode's test plugin on the CI TF2 server, one server run with
// a hard time limit, and taking everything off again.
//
//   bun tools/goal-lane-win.ts build <out> <mode>
//   bun tools/goal-lane-win.ts install <server> <release folder> <test .smx>
//   bun tools/goal-lane-win.ts run <server> <out> <tag> <seconds> <port> <map> [launch options...]
//   bun tools/goal-lane-win.ts restore <server> <out>
//
// build compiles aot.sp and tests/aot_<mode>_test.sp with both pinned
// SourceMod compilers (warnings fail), and packages <out>/release with the
// oldest one's aot.smx, as tools/ci.ts does. install and restore are the
// host check's (tools/host-check-install.ts: the hold folder in the server,
// every other plugin moved aside), plus what the server writes on its own
// during the runs: new files under tf/cfg and SourceMod's data folder are
// taken off, and SourceMod's logs go back to their size before the install
// (what the runs added is kept in <out>/sm-logs). run starts srcds_win64
// bots-only on 127.0.0.1 with sv_lan 1, stops it (the whole process tree)
// after <seconds>, and keeps its console.log as <out>/<tag>.console.log and
// what it added to SourceMod's logs in <out>/<tag>-logs. Exit code of run:
// 0 the server quit, 124 it ran out of time.

import { spawn, spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { copyFile, mkdir, readdir, readFile, rename, rm, stat, truncate, writeFile } from "node:fs/promises";
import { join, resolve } from "node:path";

import { isAotDoc } from "./aot-files";
import { holdFolder, installForCheck, restoreServer } from "./host-check-install";
import { COMPILERS, compilePlugin, run } from "./sourcemod";

const LOGS = "addons/sourcemod/logs";
/** Folders under tf/ where a run may leave new files of its own. */
const SWEPT = ["cfg", "addons/sourcemod/data"];
const EXTRA = "goal-lane-before.json";

type Before = { files: Record<string, string[]>; logs: Record<string, number> };

async function filesUnder(root: string, prefix = ""): Promise<string[]> {
	const folder = join(root, prefix);
	if (!existsSync(folder)) return [];
	const found: string[] = [];
	for (const entry of await readdir(folder, { withFileTypes: true })) {
		const path = prefix ? `${prefix}/${entry.name}` : entry.name;
		if (entry.isDirectory()) found.push(...(await filesUnder(root, path)));
		else found.push(path);
	}
	return found;
}

async function logSizes(tf: string): Promise<Record<string, number>> {
	const sizes: Record<string, number> = {};
	for (const name of await filesUnder(join(tf, LOGS))) sizes[name] = (await stat(join(tf, LOGS, name))).size;
	return sizes;
}

/** Copies what each SourceMod log gained since `before` into `out`. */
async function keepNewLogs(tf: string, before: Record<string, number>, out: string): Promise<void> {
	for (const [name, size] of Object.entries(await logSizes(tf))) {
		const start = before[name] ?? 0;
		if (size <= start) continue;
		await mkdir(join(out, name, ".."), { recursive: true });
		await writeFile(join(out, name), (await readFile(join(tf, LOGS, name))).subarray(start));
	}
}

async function build(given: string, mode: string): Promise<void> {
	// spcomp runs in the scripting folder, so the output path must not be relative.
	const out = resolve(given);
	await mkdir(out, { recursive: true });
	const smx: string[] = [];
	for (const compiler of COMPILERS) {
		const plugin = join(out, `aot-${compiler.version}.smx`);
		await compilePlugin(compiler, "aot.sp", plugin);
		const test = join(out, `aot_${mode}_test-${compiler.version}.smx`);
		await compilePlugin(compiler, `tests/aot_${mode}_test.sp`, test);
		console.log(`aot.sp and tests/aot_${mode}_test.sp compile with SourceMod ${compiler.version}`);
		smx.push(plugin, test);
	}
	process.stdout.write(run(process.execPath, ["tools/package.ts", "--smx", smx[0] as string, "--out", join(out, "release")]));
	await copyFile(smx[1] as string, join(out, `aot_${mode}_test.smx`));
}

async function install(server: string, release: string, testSmx: string): Promise<void> {
	const tf = join(server, "tf");
	const files = (await filesUnder(release))
		.filter((path) => !isAotDoc(path))
		.map((path) => ({ from: join(release, path), to: path }));
	const name = testSmx.replace(/^.*[\\/]/, "");
	files.push({ from: testSmx, to: `addons/sourcemod/plugins/${name}` });
	// Taken before the install, so the release's own files count as new and the hold folder has them as added.
	const before: Before = { files: {}, logs: await logSizes(tf) };
	for (const folder of SWEPT) before.files[folder] = await filesUnder(join(tf, folder));
	await installForCheck(server, files, process.env.GOAL_ALONE !== "0");
	await writeFile(join(holdFolder(server), EXTRA), JSON.stringify(before));
	console.log(`installed ${files.length} files on ${server}; plugins: ${(await readdir(join(tf, "addons/sourcemod/plugins"))).filter((f) => f.endsWith(".smx")).join(" ")}`);
}

async function restore(server: string, out: string): Promise<void> {
	const tf = join(server, "tf");
	const extra = join(holdFolder(server), EXTRA);
	const before = existsSync(extra) ? (JSON.parse(await readFile(extra, "utf8")) as Before) : null;
	if (!(await restoreServer(server, join(out, "navs")))) {
		console.log(`nothing to restore on ${server}`);
		return;
	}
	if (before) {
		for (const folder of SWEPT) {
			const had = new Set(before.files[folder] ?? []);
			for (const path of await filesUnder(join(tf, folder))) {
				if (!had.has(path)) {
					console.log(`taking off tf/${folder}/${path}, written during the runs`);
					await rm(join(tf, folder, path), { force: true });
				}
			}
		}
		await keepNewLogs(tf, before.logs, join(out, "sm-logs"));
		for (const [name, size] of Object.entries(await logSizes(tf))) {
			const start = before.logs[name];
			if (start === undefined) await rm(join(tf, LOGS, name), { force: true });
			else if (size > start) await truncate(join(tf, LOGS, name), start);
		}
	}
	console.log(`restored ${server}`);
}

function serverRun(server: string, seconds: number, args: string[]): Promise<string> {
	const binary = join(server, "srcds_win64.exe");
	if (!existsSync(binary)) throw new Error(`no srcds_win64.exe in ${server}`);
	return new Promise((done) => {
		// srcds needs a console of its own, or it stops at once with "CTextConsoleWin32::GetLine":
		// start /wait gives it one, minimized, and hands on its exit code (as Renown's plugin tests do).
		const child = spawn("cmd.exe", ["/c", "start", '"aot-goal-lane"', "/wait", "/min", binary, ...args], {
			cwd: server,
			stdio: "ignore",
			windowsHide: true,
			windowsVerbatimArguments: true,
		});
		const timer = setTimeout(() => {
			if (child.pid) spawnSync("taskkill", ["/F", "/T", "/PID", String(child.pid)], { stdio: "ignore" });
			done("timeout");
		}, seconds * 1000);
		child.on("exit", (code) => {
			clearTimeout(timer);
			done(code === null ? "exit code unknown" : `exit code ${code > 0xffff || code < 0 ? `0x${(code >>> 0).toString(16)}` : code}`);
		});
		child.on("error", (error) => {
			clearTimeout(timer);
			done(`could not start: ${error.message}`);
		});
	});
}

async function runOne(server: string, out: string, tag: string, seconds: number, port: string, map: string, options: string[]): Promise<number> {
	const tf = join(server, "tf");
	await mkdir(out, { recursive: true });
	await rm(join(tf, "console.log"), { force: true });
	const logs = await logSizes(tf);
	// sv_lan on the command line: a server.cfg runs only after the first map, and a LAN setting that changes
	// between maps restarts the Steam session. No voice, no uploads; an empty server must not sleep.
	const args = ["-game", "tf", "-console", "-condebug", "-nohltv", "-port", port, "+ip", "127.0.0.1", ...options];
	args.push("+maxplayers", "32", "+sv_lan", "1", "+sv_voiceenable", "0", "+sv_allowupload", "0", "+tf_allow_server_hibernation", "0", "+map", map);
	const started = Date.now();
	const how = await serverRun(server, seconds, args);
	// Windows lets go of the server's files a moment after it is gone.
	await new Promise((wait) => setTimeout(wait, 3000));
	if (existsSync(join(tf, "console.log"))) await rename(join(tf, "console.log"), join(out, `${tag}.console.log`));
	await keepNewLogs(tf, logs, join(out, `${tag}-logs`));
	console.log(`GOAL-EXIT ${tag} ${how === "timeout" ? `timeout after ${seconds} s` : how} (${Math.round((Date.now() - started) / 1000)} s)`);
	return how === "timeout" ? 124 : 0;
}

const [command, ...rest] = process.argv.slice(2);
try {
	if (command === "build" && rest.length === 2) await build(rest[0] as string, rest[1] as string);
	else if (command === "install" && rest.length === 3) await install(rest[0] as string, rest[1] as string, rest[2] as string);
	else if (command === "restore" && rest.length === 2) await restore(rest[0] as string, rest[1] as string);
	else if (command === "run" && rest.length >= 6) {
		const [server, out, tag, seconds, port, map, ...options] = rest as [string, string, string, string, string, string, ...string[]];
		process.exitCode = await runOne(server, out, tag, Number(seconds), port, map, options);
	} else {
		console.error("usage: bun tools/goal-lane-win.ts build|install|run|restore ... (see the header)");
		process.exitCode = 64;
	}
} catch (error) {
	console.error(`GOAL-ERROR ${error instanceof Error ? error.message : String(error)}`);
	process.exitCode = 1;
}
