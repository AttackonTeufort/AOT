// The Tank hit check (#98): does what a player sees of a Tank on a payload map
// take his shots, and how smoothly does the payload bar follow it?
//
//   bun tools/tank-hit-check.ts --server <srcds folder> --map <map> [--release <zip>]
//       [--out <folder>] [--port 27155]
//
// --server   a TF2 dedicated server with Metamod:Source and SourceMod, not
//            running; its own plugins are moved aside for the run.
// --release  a release's zip in place of the code checked out.
// --out      where the console log and the results go, default dist/tank-hit.
//
// It reads the Tank's models out of the server's files (tools/tank-models.ts),
// gives points on their outside to the test plugin
// (addons/sourcemod/scripting/tests/aot_tank_hit_test.sp), plays the mission
// adv_wormhole_wreck on the map and prints the plugin's lines. Exit 0 when
// every shot at the Tank hit it. Linux only: the sweep's lane runs it
// (tools/map-sweep-lane.sh with TANK_HIT=1, .github/workflows/tank-hit.yml).

import { spawn } from "node:child_process";
import { existsSync } from "node:fs";
import { copyFile, mkdir, readFile, writeFile } from "node:fs/promises";
import { join, resolve } from "node:path";

import type { AotFile } from "./aot-files";
import { installForCheck, restoreServer } from "./host-check-install";
import { COMPILERS, compilePlugin, run } from "./sourcemod";
import { boxCorners, extents, type Model, onTank, outsideHitBoxes, outsidePoints, placedBones, readTankModels, SIDES, TANK_PARTS, type Vec } from "./tank-models";
import { releaseFiles } from "./win-check";

/** Seconds a run gets: the server's start and map, a mesh if the map has none, three Tanks. */
const RUN_SECONDS = 1700;
/** Points per part and side. */
const POINTS = 30;
const MISSION = "adv_wormhole_wreck";

const show = ({ max, min }: { max: Vec; min: Vec }) => `(${min.map((value) => value.toFixed(0)).join(" ")})(${max.map((value) => value.toFixed(0)).join(" ")})`;

/** A script that compares where the bones of the Tank in play and of its parts are with where the files put them. */
function boneScript(models: Model[]): string {
	const rows = models.flatMap((model, part) =>
		placedBones(models[0] as Model, model)
			.slice(0, 64)
			.map((placed, bone) => `	[${part}, "${model.bones[bone]?.name}", ${[3, 7, 11].map((cell) => (placed[cell] as number).toFixed(2)).join(", ")}],`)
	);
	return `// Written by tools/tank-hit-check.ts.
local names = ${JSON.stringify(TANK_PARTS)}
local bones = [
${rows.join("\n")}
]
local scale = self.GetModelScale()
local origin = self.GetOrigin()
local axes = [self.GetForwardVector(), self.GetRightVector() * -1.0, self.GetUpVector()]
local function check(entity, part) {
	local far = 0.0
	local name = "none"
	local found = 0
	foreach (bone in bones) {
		if (bone[0] != part) continue
		local id = entity.LookupBone(bone[1])
		if (id < 0) continue
		found++
		local at = entity.GetBoneOrigin(id) - origin
		local turn = entity.GetBoneAngles(id)
		local text = ""
		local off = 0.0
		foreach (row, axis in axes) {
			local is = at.Dot(axis) / scale
			off += (is - bone[2 + row]) * (is - bone[2 + row])
			text += " " + is
		}
		foreach (way in [turn.Forward(), turn.Left(), turn.Up()]) text += " | " + way.Dot(axes[0]) + " " + way.Dot(axes[1]) + " " + way.Dot(axes[2])
		off = sqrt(off)
		if (off > far) { far = off; name = bone[1] }
		if (off > 3.0) printl("[TANKHIT] BONE " + names[part] + " " + bone[1] + " file=" + bone[2] + " " + bone[3] + " " + bone[4] + " play=" + text)
	}
	printl("[TANKHIT] BONES " + names[part] + " found=" + found + " furthest_off=" + far + " bone=" + name + " scale=" + scale)
}
check(self, 0)
for (local child = self.FirstMoveChild(); child != null; child = child.NextMovePeer()) {
	foreach (part, name in names) if (part > 0 && child.GetModelName().find(name) != null) check(child, part)
}
`;
}

/** This code as a release folder. */
export async function buildRelease(out: string): Promise<string> {
	const smx = join(out, "aot.smx");
	await compilePlugin(COMPILERS[0], "aot.sp", smx);
	const folder = join(out, "release");
	run(process.execPath, ["tools/package.ts", "--smx", smx, "--out", folder]);
	return folder;
}

/** A server on the map until the test plugin prints its result (tag) or the time is up; its console log. */
export async function play(server: string, port: number, map: string, tag = "TANKHIT", seconds = RUN_SECONDS, options: readonly string[] = []): Promise<string> {
	const args = ["-game", "tf", "-console", "-condebug", "-nohltv", "-port", String(port), "+ip", "127.0.0.1", "+maxplayers", "32", "+sv_lan", "1"];
	args.push("+tf_allow_server_hibernation", "0", ...options, "+map", map);
	const child = spawn(join(server, "srcds_run_64"), args, { cwd: server, stdio: "ignore" });
	let ended = "";
	child.on("exit", (code, signal) => {
		ended = signal ?? `exit code ${code}`;
	});
	child.on("error", (error) => {
		ended = error.message;
	});
	const log = join(server, "tf/console.log");
	const read = async () => (existsSync(log) ? await readFile(log, "latin1") : "");
	const deadline = Date.now() + seconds * 1000;
	while (ended === "" && Date.now() < deadline && !(await read()).includes(`[${tag}] RESULT`)) {
		await new Promise((done) => setTimeout(done, 2000));
	}
	console.log(`the server ${ended === "" ? "ran to the end of the check" : `stopped: ${ended}`}`);
	if (ended === "") child.kill("SIGKILL");
	await new Promise((done) => setTimeout(done, 2000));
	return await read();
}

/** AOT's settings with the test's mission, the humans on RED. */
export async function missionSettings(files: AotFile[], out: string, team = "red"): Promise<void> {
	const cfg = files.find(({ to }) => to === "cfg/sourcemod/aot.cfg");
	if (!cfg) {
		throw new Error("the release has no cfg/sourcemod/aot.cfg");
	}
	let settings = await readFile(cfg.from, "utf8");
	for (const [name, value] of [["aot_popfile", MISSION], ["aot_team_start", team], ["aot_blu_role", "attack"]]) {
		settings = settings.replace(new RegExp(`^${name} .*$`, "m"), `${name} "${value}"`);
	}
	await writeFile(join(out, "aot.cfg"), settings);
	cfg.from = join(out, "aot.cfg");
}

async function main(argv: readonly string[]): Promise<void> {
	const given = new Map<string, string>();
	for (let index = 0; index < argv.length; index += 2) {
		given.set(argv[index] as string, argv[index + 1] ?? "");
	}
	const map = given.get("--map");
	if (!given.get("--server") || !map) {
		throw new Error("--server <srcds folder> and --map <map> are required");
	}
	const server = resolve(given.get("--server") as string);
	const out = resolve(given.get("--out") ?? "dist/tank-hit");
	await mkdir(out, { recursive: true });

	const models = readTankModels(join(server, "tf/tf2_misc_dir.vpk"));
	const tank = models[0] as Model;
	const parts = models.map((model) => onTank(tank, model));
	for (const [index, places] of parts.entries()) {
		console.log(`[TANKHIT] MODEL ${TANK_PARTS[index]} bones=${models[index]?.bones.length} vertices=${places.length} seen=${show(extents(places))}`);
	}
	console.log(`[TANKHIT] MODEL hull=${show(tank.hull)} hit_boxes=${tank.boxes.length} ${show(extents(boxCorners(tank)))} all_seen=${show(extents(parts.flat()))}`);
	const points = outsidePoints(parts, POINTS);
	console.log(`[TANKHIT] MODEL points=${points.length} ${SIDES.map((side, index) => `${side}=${points.filter((point) => point.side === index).length}`).join(" ")}`);
	for (const box of tank.boxes) {
		console.log(`[TANKHIT] MODEL hit_box bone=${tank.bones[box.bone]?.name} ${show(extents(boxCorners({ bones: tank.bones, boxes: [box] })))}`);
	}
	const bare = outsideHitBoxes(tank, points);
	console.log(`[TANKHIT] MODEL points_without_hit_box=${bare.length} ${bare.map(({ at, side }) => `${SIDES[side]}=${at.map((value) => value.toFixed(0)).join(",")}`).join(" ")}`);
	const { max, min } = extents(parts.flat());
	const lines = [[...min, ...max], ...points.map((point) => [point.side, point.part, ...point.at, bare.includes(point) ? 1 : 0])].map((row) => row.map((value) => Number(value.toFixed(2))).join(" "));
	await writeFile(join(out, "points.txt"), `${lines.join("\n")}\n`);
	await writeFile(join(out, "bones.nut"), boneScript(models));

	const smx = join(out, "aot_tank_hit_test.smx");
	await compilePlugin(COMPILERS[0], "tests/aot_tank_hit_test.sp", smx);
	const release = given.get("--release");
	const files: AotFile[] = await releaseFiles(release ? resolve(release) : await buildRelease(out), out);
	await missionSettings(files, out);
	files.push(
		{ from: smx, to: "addons/sourcemod/plugins/aot_tank_hit_test.smx" },
		{ from: join(out, "points.txt"), to: "addons/sourcemod/data/aot_tank_points.txt" },
		{ from: join(out, "bones.nut"), to: "scripts/vscripts/aot_tank_bones.nut" }
	);
	await installForCheck(server, files, true);
	let log = "";
	try {
		log = await play(server, Number(given.get("--port") ?? 27155), map);
		await copyFile(join(server, "tf/console.log"), join(out, "console.log")).catch(() => undefined);
	} finally {
		await restoreServer(server);
	}
	const wanted = /\[TANKHIT\]|^L .*(\[SM\]|error)|AOT: |AN ERROR HAS OCCURRED/i;
	console.log(log.split(/\r?\n/).filter((line) => wanted.test(line)).map((line) => line.slice(0, 400)).slice(0, 600).join("\n"));
	const passed = / pass=1/.test(/\[TANKHIT\] RESULT.*/.exec(log)?.[0] ?? "");
	console.log(`${passed ? "pass" : "FAIL"}  ${map}: ${/\[TANKHIT\] RESULT (.*)/.exec(log)?.[1] ?? "no result (see console.log)"}`);
	process.exitCode = passed ? 0 : 1;
}

if (import.meta.main) {
	await main(process.argv.slice(2)).catch((error) => {
		console.error(error instanceof Error ? error.message : String(error));
		process.exitCode = 2;
	});
}
