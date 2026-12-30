// The in-game check: runs an Attack on Teufort release on a real TF2 server,
// with no other plugin, and reports for each map whether the mission loaded,
// wave 1 started and the robots left their spawn, and whether what AOT gives
// people who add maps and missions works there: the map file, the admin
// commands, a plugin's map edit and a switch to the map's second mission.
// It also reads the robot icons TF2 sends for every wave of the mission and
// fails a map that names one TF2 does not ship (tools/host-check-icons.ts),
// and checks the nests AOT makes for the robot Engineers and that they build
// on them (tools/host-check-nests.ts).
//
//   bun tools/host-check.ts --server <srcds folder> [--maps ctf_2fort,pl_upward]
//       [--pack <folder>] [--release <zip or folder>] [--port 27155]
//       [--with-plugins] [--out <folder>] [--mission <name>] [--default-mission <name>]
//       [--sweep] [--sweep-missions a,b] [--catalogue <missions.cfg>]
//   bun tools/host-check.ts --server <srcds folder> --restore
//
// --server        a TF2 dedicated server with Metamod:Source and SourceMod,
//                 not running. Use a test server, not a live one.
// --maps          default: every map whose map file lists a mission, in the
//                 release and in the pack.
// --pack          a map pack to install on top of the release: a folder laid
//                 out like tf/ (examples/map-pack). Its maps are checked too.
// --release       a release zip or folder to check; default: this checkout,
//                 built and packaged now (tools/package.ts).
// --with-plugins  keep the server's own plugins loaded. Without it they are
//                 moved aside for the run, so AOT is shown to run alone.
// --out           where the run's console.log goes, default dist/host-check.
// --mission       every map runs this mission instead of its own.
// --default-mission  aot_default_mission for the run, or random; default AOT_DEFAULT_MISSION.
// --sweep         after each map's check, load every mission of the catalogue
//                 the map offers and check TF2 runs it (tools/host-check-sweep.ts);
//                 --sweep-missions only these. --catalogue: the catalogue to
//                 offer when the release has none yet (default: this checkout's).
// --restore       undo a check that was cut off.
//
// The check plugin (addons/sourcemod/scripting/tests/aot_host_check.sp) does
// the work in the game and changes the maps itself; this tool installs,
// starts the server, reads the console and puts the server back as it was
// (tools/host-check-install.ts). Exit code 1 when a map fails.

import { spawn, spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { copyFile, mkdir, readdir, readFile, rm, stat, writeFile } from "node:fs/promises";
import { join, relative, resolve } from "node:path";

import { type AotFile, repoRoot } from "./aot-files";
import { CASES_MAP, CASES_TEXT, expectedProblemLines, pluginProblemLines } from "./map-file-cases";
import { MAP_FILE_DIR, readMapFiles } from "./map-files";
import { iconProblems, iconSummary, readWaveIcons } from "./host-check-icons";
import { nestProblems, nestSummary, readNests, stageNestProblems } from "./host-check-nests";
import { cashHudProblems, cashHudSummary, readCashHud } from "./host-check-cash-hud";
import { reportIntel } from "./host-check-intel";
import { reportNavBuilds } from "./host-check-nav";
import { reportTanks, TANK_ARGS } from "./host-check-tank";
import { buildUnitTests } from "./host-check-units";
import { holdFolder, installForCheck, restoreServer } from "./host-check-install";
import { ENDS_ARGS, endsSeconds, reportEnds } from "./host-check-ends";
import { reportSides, SIDE_ARGS, sideSeconds } from "./host-check-side";
import { reportRestarts } from "./host-check-restart";
import { reportStands } from "./host-check-stands";
import { reportCartGoal, reportGiantGrow, reportObjective } from "./host-check-objective";
import { reportRobotSizes } from "./host-check-size";
import { missionRunFiles, reportSweep, sweepSeconds } from "./host-check-sweep";
import { missionNameProblem } from "./mission-survey";
import { COMPILERS, compilePlugin, run, windowsTar } from "./sourcemod";

/** Seconds the server gets to start and load the first map (slow on a busy disk). */
const BOOT_SECONDS = 900;
/** Seconds one map gets: its load, the ready-up, wave 1 and the watch. */
const MAP_SECONDS = 300;
/** Seconds more a map may take when AOT makes its navigation mesh first (nav.inc). */
const NAV_SECONDS = 900;
const MAPS_FILE = "addons/sourcemod/data/aot_host_check_maps.txt";

type Options = {
	catalogue: string;
	defaultMission: string;
	maps: string[];
	mission: string;
	out: string;
	pack: string;
	port: number;
	release: string;
	restore: boolean;
	server: string;
	sweep: boolean;
	sweepMissions: string[];
	withPlugins: boolean;
};

function readArgs(argv: readonly string[]): Options {
	const options: Options = {
		catalogue: "",
		defaultMission: "",
		maps: [],
		mission: "",
		out: join(repoRoot, "dist/host-check"),
		pack: "",
		port: 27155,
		release: "",
		restore: false,
		server: "",
		sweep: false,
		sweepMissions: [],
		withPlugins: false,
	};
	for (let index = 0; index < argv.length; index++) {
		const name = argv[index];
		if (name === "--with-plugins" || name === "--sweep" || name === "--restore") {
			if (name === "--sweep") options.sweep = true;
			else if (name === "--restore") options.restore = true;
			else options.withPlugins = true;
			continue;
		}
		const value = argv[++index];
		if (value === undefined) throw new Error(`${name} needs a value`);
		if (name === "--server") options.server = resolve(value);
		else if (name === "--maps") options.maps = value.split(",").filter(Boolean);
		else if (name === "--release") options.release = resolve(value);
		else if (name === "--pack") options.pack = resolve(value);
		else if (name === "--port") options.port = Number(value);
		else if (name === "--out") options.out = resolve(value);
		else if (name === "--mission") options.mission = value;
		else if (name === "--default-mission") options.defaultMission = value;
		else if (name === "--sweep-missions") options.sweepMissions = value.split(",").filter(Boolean);
		else if (name === "--catalogue") options.catalogue = resolve(value);
		else throw new Error(`unknown option ${name}`);
	}
	if (!options.server) throw new Error("--server <srcds folder> is required");
	if (options.mission && missionNameProblem(options.mission)) throw new Error(missionNameProblem(options.mission));
	return options;
}

/** The maps whose map file lists a mission, in each folder laid out like tf/. */
async function listedMaps(folders: readonly string[]): Promise<string[]> {
	const maps = new Set<string>();
	for (const folder of folders) {
		for (const file of await readMapFiles(folder)) {
			if (file.missions.length > 0) maps.add(file.map);
		}
	}
	return [...maps];
}

/** Every file under a folder, as paths relative to it with forward slashes. */
async function filesUnder(folder: string, prefix = ""): Promise<string[]> {
	const found: string[] = [];
	for (const entry of await readdir(join(folder, prefix), { withFileTypes: true })) {
		const path = prefix ? `${prefix}/${entry.name}` : entry.name;
		if (entry.isDirectory()) {
			found.push(...(await filesUnder(folder, path)));
		} else {
			found.push(path);
		}
	}
	return found;
}

/** The release as a folder: the one given, a zip unpacked, or this checkout built now. */
async function releaseFolder(given: string, work: string): Promise<string> {
	if (given && (await stat(given)).isDirectory()) {
		return given;
	}
	const folder = join(work, "release");
	await rm(folder, { force: true, recursive: true });
	await mkdir(folder, { recursive: true });
	if (given) {
		if (process.platform === "win32") run(windowsTar, ["-x", "-f", given, "-C", folder]);
		else run("unzip", ["-q", given, "-d", folder]);
		return folder;
	}
	const smx = join(work, "aot.smx");
	await compilePlugin(COMPILERS[0], "aot.sp", smx);
	run(process.execPath, ["tools/package.ts", "--smx", smx, "--out", folder]);
	return folder;
}

function serverBinary(server: string): string {
	const names = process.platform === "win32" ? ["srcds_win64.exe", "srcds.exe"] : ["srcds_run_64", "srcds_run"];
	const found = names.map((name) => join(server, name)).find((path) => existsSync(path));
	if (!found) {
		throw new Error(`no ${names.join(" or ")} in ${server}`);
	}
	return found;
}

/** Starts the server; the returned function stops it. */
function startServer(server: string, port: number, map: string, onExit: (code: number | null) => void) {
	const binary = serverBinary(server);
	// sv_lan is set here because a server.cfg runs only after the first map
	// is up: a LAN setting that changes between two maps makes the engine
	// restart its Steam session at the next map change. An empty TF2 server
	// sleeps, and SourceMod's timers sleep with it.
	const args = ["-game", "tf", "-console", "-condebug", "-port", String(port), "+ip", "127.0.0.1", ...ENDS_ARGS, ...TANK_ARGS, ...SIDE_ARGS];
	args.push("+maxplayers", "32", "+sv_lan", "1", "+tf_allow_server_hibernation", "0", "+map", map);
	const windows = process.platform === "win32";
	// On Windows srcds needs a console of its own, or it stops at once with
	// "CTextConsoleWin32::GetLine". start /wait gives it one, minimized, and
	// hands on its exit code.
	const child = windows
		? spawn("cmd.exe", ["/c", "start", '"aot-host-check"', "/wait", "/min", binary, ...args], {
				cwd: server,
				stdio: "ignore",
				windowsHide: true,
				windowsVerbatimArguments: true,
			})
		: spawn(binary, args, { cwd: server, stdio: "ignore" });
	let running = true;
	child.on("exit", (code) => {
		running = false;
		onExit(code);
	});
	child.on("error", () => {
		running = false;
		onExit(null);
	});
	return () => {
		if (!running) return;
		running = false;
		// On Windows the whole tree: cmd and the srcds it started.
		if (windows && child.pid) spawnSync("taskkill", ["/F", "/T", "/PID", String(child.pid)], { stdio: "ignore" });
		else child.kill("SIGKILL");
	};
}

type Result = { active: boolean; farthest: number; mission: string; moved: number; robots: number; wave: boolean; won: boolean };

/** What the check plugin found of the map file, the map edit and the mission switch (its EXTEND line). */
type Extend = {
	edit: boolean;
	first: boolean;
	intact: boolean;
	missions: number;
	popfile: string;
	refused: boolean;
	saved: boolean;
	switched: number;
};

function readExtends(log: string): Map<string, Extend> {
	const found = new Map<string, Extend>();
	const pattern =
		/\[HOSTCHECK\] EXTEND map=(\S+) missions=(\d+) first=(\d) edit=(\d) saved=(\d) refused=(\d) intact=(\d) switch=(-?\d) popfile=(\S*)/g;
	for (const match of log.matchAll(pattern)) {
		found.set(match[1] as string, {
			edit: match[4] === "1",
			first: match[3] === "1",
			intact: match[7] === "1",
			missions: Number(match[2]),
			popfile: match[9] ?? "",
			refused: match[6] === "1",
			saved: match[5] === "1",
			switched: Number(match[8]),
		});
	}
	return found;
}

/**
 * What did not work on a map of the things AOT gives people who add maps
 * and missions; empty when all of it did.
 */
function extendProblems(map: string, extend: Extend | undefined, log: string, mission: string, ran: string): string[] {
	if (extend === undefined) {
		return ["no report on the map file and the API"];
	}
	const problems: string[] = [];
	// A map whose file lists no mission, or that has none, runs aot_default_mission.
	if (mission) {
		if (ran.toLowerCase() !== mission.toLowerCase()) problems.push(`the map ran ${ran || "no mission"}, not ${mission} (aot_popfile)`);
	} else if (!extend.first) {
		problems.push(extend.missions > 0 ? "the map did not start with the first mission of its map file" : "the map did not run aot_default_mission");
	}
	if (!extend.edit) problems.push("the spawn point a plugin added in AOT_OnMapEdit is not on the map");
	if (!extend.saved) problems.push("sm_aot_spawn did not write to the map file");
	if (!extend.refused) problems.push("sm_aot_spawn saved coordinates that are not numbers");
	if (!extend.intact) problems.push("after sm_aot_spawn the map file lost its missions or kept its .tmp file");
	if (extend.switched === 0) problems.push("the switch to the second mission failed");
	if (!log.includes(`[AOT] ${map}: ok`)) problems.push("sm_aot_check did not say ok");
	return problems;
}

function readResults(log: string): Map<string, Result> {
	const results = new Map<string, Result>();
	const pattern =
		/\[HOSTCHECK\] RESULT map=(\S+) active=(\d) mission=(\S*) wave=(\d) robots=(\d+) moved=(\d+) farthest=(\d+)(?: mode=\d+ won=(\d))?/g;
	for (const match of log.matchAll(pattern)) {
		results.set(match[1] as string, {
			active: match[2] === "1",
			farthest: Number(match[7]),
			mission: match[3] ?? "",
			moved: Number(match[6]),
			robots: Number(match[5]),
			wave: match[4] === "1",
			won: match[8] === "1",
		});
	}
	return results;
}

// Robots that took an objective got out of their spawn, even when the round
// restarted and the ones measured last stand in it again.
const passed = (result: Result | undefined) =>
	result !== undefined && result.active && result.wave && result.robots > 0 && (result.moved > 0 || result.won);

/** Reads the console until the check is done, the server stops or time is up. */
async function watch(log: string, maps: string[], stopped: () => string | null, extraSeconds: number): Promise<string> {
	const deadline = Date.now() + (BOOT_SECONDS + maps.length * (MAP_SECONDS + NAV_SECONDS) + extraSeconds) * 1000;
	let reported = 0;
	for (;;) {
		await new Promise((done) => setTimeout(done, 2000));
		const text = existsSync(log) ? await readFile(log, "utf8") : "";
		const results = readResults(text);
		for (const [map, result] of [...results].slice(reported)) {
			console.log(
				`${passed(result) ? "pass" : "FAIL"}  ${map}: mission ${result.mission || "none"}, wave 1 ${result.wave ? "started" : "did not start"}, ${result.moved} of ${result.robots} robots left their spawn (farthest ${result.farthest} units)${result.won ? ", the robots took an objective" : ""}`
			);
		}
		reported = results.size;
		if (text.includes("[HOSTCHECK] DONE")) return "";
		// A server without the map it is sent to stays where it is, with nothing more to report.
		const missing = /(?:map load|changelevel) failed: (\S+) not found/i.exec(text)?.[1];
		if (missing) return `the server stopped (it has no map ${missing})`;
		const exit = stopped();
		if (exit !== null) return `the server stopped (${exit})`;
		if (Date.now() > deadline) return "the check ran out of time";
	}
}

/** Sizes of SourceMod's error logs, to find what a run adds to them. */
async function errorLogSizes(tf: string): Promise<Map<string, number>> {
	const folder = join(tf, "addons/sourcemod/logs");
	const sizes = new Map<string, number>();
	for (const name of existsSync(folder) ? await readdir(folder) : []) {
		if (/^errors_.*\.log$/.test(name)) sizes.set(name, (await stat(join(folder, name))).size);
	}
	return sizes;
}

async function newErrorLines(tf: string, before: Map<string, number>): Promise<string[]> {
	const lines: string[] = [];
	for (const [name, size] of await errorLogSizes(tf)) {
		const start = before.get(name) ?? 0;
		if (size > start) {
			const text = (await readFile(join(tf, "addons/sourcemod/logs", name))).subarray(start).toString("utf8");
			lines.push(...text.split(/\r?\n/).filter(Boolean));
		}
	}
	return lines;
}

async function check(options: Options): Promise<boolean> {
	const tf = join(options.server, "tf");
	await mkdir(options.out, { recursive: true });
	const release = await releaseFolder(options.release, options.out);
	const folders = options.pack ? [release, options.pack] : [release];
	const maps = options.maps.length > 0 ? options.maps : await listedMaps(folders);
	const checkSmx = join(options.out, "aot_host_check.smx");
	await compilePlugin(COMPILERS[0], "tests/aot_host_check.sp", checkSmx);
	const mapsFile = join(options.out, "maps.txt");
	await writeFile(mapsFile, `${maps.join("\n")}\n`);

	// The pack goes on top of the release, as on a server.
	const byPath = new Map<string, AotFile>();
	for (const folder of folders) {
		for (const path of await filesUnder(folder)) {
			if (path !== "README.md" && path !== "LICENSE") byPath.set(path, { from: join(folder, path), to: path });
		}
	}
	for (const extra of await missionRunFiles(options, release, options.out)) byPath.set(extra.to, extra);
	const files = [...byPath.values()];
	// The file the plugin's reader and tools/map-files.ts must read alike.
	const casesFile = join(options.out, `${CASES_MAP}.ini`);
	await writeFile(casesFile, CASES_TEXT);
	files.push(
		{ from: checkSmx, to: "addons/sourcemod/plugins/aot_host_check.smx" },
		...(await buildUnitTests(options.out)),
		{ from: mapsFile, to: MAPS_FILE },
		{ from: casesFile, to: `${MAP_FILE_DIR}/${CASES_MAP}.ini` }
	);

	const errorsBefore = await errorLogSizes(tf);
	let exit: string | null = null;
	let stop = () => undefined as void;
	const undo = async () => {
		stop();
		// Windows lets go of the server's files a moment after it is gone.
		await new Promise((done) => setTimeout(done, 3000));
		if (existsSync(join(tf, "console.log"))) await copyFile(join(tf, "console.log"), join(options.out, "console.log"));
		await restoreServer(options.server, join(options.out, "navs"));
	};
	process.once("SIGINT", () => void undo().then(() => process.exit(130)));
	await installForCheck(options.server, files, !options.withPlugins);
	let failure = "";
	let errors: string[] = [];
	try {
		console.log(`AOT on ${options.server}, ${options.withPlugins ? "with the server's plugins" : "alone"}: ${maps.join(", ")}`);
		stop = startServer(options.server, options.port, maps[0] as string, (code) => {
			exit = code === null ? "exit code unknown" : `exit code ${code > 0xffff ? `0x${(code >>> 0).toString(16)}` : code}`;
		});
		failure = await watch(join(tf, "console.log"), maps, () => exit, sweepSeconds(options, maps.length) + endsSeconds(maps.length) + sideSeconds(maps.length));
		errors = await newErrorLines(tf, errorsBefore);
	} finally {
		await undo();
	}

	const log = existsSync(join(options.out, "console.log")) ? await readFile(join(options.out, "console.log"), "utf8") : "";
	const results = readResults(log);
	const loaded = /\[HOSTCHECK\] (sourcemod=.*)/.exec(log)?.[1];
	if (loaded) console.log(loaded.trim());
	const navFailed = !reportNavBuilds(log);
	for (const map of maps.filter((name) => !results.has(name))) {
		console.log(`FAIL  ${map}: no result`);
	}
	const extended = readExtends(log);
	let extendFailed = false;
	for (const map of maps.filter((name) => results.has(name))) {
		const extend = extended.get(map);
		const problems = extendProblems(map, extend, log, options.mission, results.get(map)?.mission ?? "");
		extendFailed ||= problems.length > 0;
		const switched = extend?.switched === 1 ? `, switched to its second mission (TF2 runs ${extend.popfile})` : "";
		console.log(
			problems.length > 0
				? `FAIL  ${map}, map file and API: ${problems.join("; ")}`
				: `pass  ${map}, map file and API: ${extend?.missions} listed, sm_aot_check ok, a plugin's spawn point kept, sm_aot_spawn saved and refused bad input${switched}`
		);
	}
	const icons = readWaveIcons(log);
	let iconsFailed = false;
	for (const map of maps.filter((name) => results.get(name)?.active)) {
		const problems = iconProblems(icons.get(map));
		iconsFailed ||= problems.length > 0;
		console.log(
			problems.length > 0
				? `FAIL  ${map}, wave panel: ${problems.join("; ")}`
				: `pass  ${map}, wave panel: ${iconSummary(icons.get(map) ?? [])}`
		);
	}
	const nests = readNests(log);
	let nestsFailed = false;
	for (const map of maps.filter((name) => results.get(name)?.active)) {
		const problems = [...nestProblems(map, nests.get(map)), ...stageNestProblems(map, log)];
		nestsFailed ||= problems.length > 0;
		const found = nests.get(map);
		console.log(problems.length > 0 || !found ? `FAIL  ${map}, Engineer nests: ${problems.join("; ")}` : `pass  ${map}, Engineer nests: ${nestSummary(found)}`);
	}
	const cash = readCashHud(log);
	let cashFailed = false;
	for (const map of maps.filter((name) => results.get(name)?.active)) {
		const problems = cashHudProblems(cash.get(map));
		cashFailed ||= problems.length > 0;
		const found = cash.get(map);
		console.log(problems.length > 0 || !found ? `FAIL  ${map}, BLU credits: ${problems.join("; ")}` : `pass  ${map}, BLU credits: ${cashHudSummary(found)}`);
	}
	const intelFailed = !reportIntel(log, maps.filter((name) => results.get(name)?.active));
	const tankFailed = !reportTanks(log);
	const restartFailed = !reportRestarts(log, maps.filter((name) => results.get(name)?.active));
	const endsFailed = !reportEnds(log);
	const sideFailed = [reportSides(log), reportStands(log), reportObjective(log), reportCartGoal(log), reportGiantGrow(log), reportRobotSizes(log)].includes(false);
	const parityFailed = !reportParity(log);
	const sweepFailed = options.sweep && !reportSweep(log, maps.filter((name) => results.has(name)));
	if (failure) console.log(`FAIL  ${failure}`);
	const ownErrors = errors.filter((line) => /aot(_host_check)?\.smx/.test(line));
	if (errors.length > 0) {
		console.log(`SourceMod logged ${errors.length} error lines during the run (${ownErrors.length} from AOT):`);
		for (const line of errors.slice(0, 20)) console.log(`  ${line}`);
	}
	console.log(`console log: ${relative(process.cwd(), join(options.out, "console.log"))}; the server's files are back as they were`);
	return !failure && !navFailed && !extendFailed && !iconsFailed && !nestsFailed && !cashFailed && !restartFailed && !endsFailed && !sideFailed && !intelFailed && !tankFailed && !parityFailed && !sweepFailed && ownErrors.length === 0 && maps.every((map) => passed(results.get(map)));
}

/** Whether the plugin found problems in the cases file on the same lines as tools/map-files.ts. */
function reportParity(log: string): boolean {
	const expected = expectedProblemLines();
	const found = pluginProblemLines(log);
	if (found === null) {
		console.log(`FAIL  map file reader: the plugin did not check ${CASES_MAP}.ini`);
		return false;
	}
	const same = found.length === expected.length && found.every((line, index) => line === expected[index]);
	console.log(
		same
			? `pass  map file reader: the plugin and tools/map-files.ts find problems on the same ${expected.length} lines of ${CASES_MAP}.ini`
			: `FAIL  map file reader: the plugin found problems on lines ${found.join(", ")}, tools/map-files.ts on ${expected.join(", ")}`
	);
	return same;
}

try {
	const options = readArgs(process.argv.slice(2));
	if (options.restore) {
		const restored = await restoreServer(options.server, join(options.out, "navs"));
		console.log(restored ? "restored" : `nothing to restore: ${holdFolder(options.server)} is not there`);
	} else if (!(await check(options))) {
		process.exitCode = 1;
	}
} catch (error) {
	console.error(error instanceof Error ? error.message : String(error));
	process.exitCode = 1;
}
