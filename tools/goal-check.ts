// The goal check (#71): do the robots play a mode's own objective on a map,
// and is the wave lost to it?
//
//   bun tools/goal-check.ts --server <srcds folder> --map <map> [--release <zip>]
//       [--max <n>] [--seconds <n>] [--out <folder>] [--port 27155]
//
// The mode is the map's prefix: pd_ (Player Destruction) or rd_ (Robot
// Destruction), or cp_, where the humans attack on BLU and take a point (#96,
// #102: tests/aot_cp_test.sp, mode rules). The mode's own test plugin (tests/aot_<mode>_test.sp) plays
// waves with bots until one is lost, or for --seconds of wave (900).
// --max lowers the map's win score, so a short run can see the wave lost to
// it; 0 keeps the map's own. The mission is one without a Tank, the humans'
// side RED. Exit 0 when a running wave was lost and AOT said it was lost to
// the objective. Linux only: the sweep's lane runs it (tools/map-sweep-lane.sh
// with GOAL=1, .github/workflows/goal-test.yml).

import { copyFile, mkdir } from "node:fs/promises";
import { join, resolve } from "node:path";

import type { AotFile } from "./aot-files";
import { installForCheck, restoreServer } from "./host-check-install";
import { COMPILERS, compilePlugin } from "./sourcemod";
import { buildRelease, missionSettings, play } from "./tank-hit-check";
import { releaseFiles } from "./win-check";

const MODES = ["pd", "rd", "cp"];
/** The server's start, a mesh when the map has none, and the wait for the first wave. */
const START_SECONDS = 900;

async function main(argv: readonly string[]): Promise<void> {
	const given = new Map<string, string>();
	for (let index = 0; index < argv.length; index += 2) {
		given.set(argv[index] as string, argv[index + 1] ?? "");
	}
	const map = given.get("--map") ?? "";
	const mode = map.split("_")[0] as string;
	if (!given.get("--server") || !MODES.includes(mode)) {
		throw new Error(`--server <srcds folder> and --map <map> are required, a map of ${MODES.map((name) => `${name}_`).join(" or ")}`);
	}
	const server = resolve(given.get("--server") as string);
	const out = resolve(given.get("--out") ?? "dist/goal");
	const seconds = Number(given.get("--seconds") || 900);
	await mkdir(out, { recursive: true });

	const smx = join(out, `aot_${mode}_test.smx`);
	await compilePlugin(COMPILERS[0], `tests/aot_${mode}_test.sp`, smx);
	const release = given.get("--release");
	const files: AotFile[] = await releaseFiles(release ? resolve(release) : await buildRelease(out), out);
	await missionSettings(files, out, mode === "cp" ? "blu" : "red");
	files.push({ from: smx, to: `addons/sourcemod/plugins/aot_${mode}_test.smx` });
	await installForCheck(server, files, true);
	const tag = `${mode.toUpperCase()}TEST`;
	let log = "";
	try {
		const options = [`-aot_${mode}_test_seconds`, String(seconds), ...(mode === "cp" ? ["-aot_cp_test_mode", "rules"] : [`-aot_${mode}_test_max`, given.get("--max") || "0"])];
		log = await play(server, Number(given.get("--port") ?? 27155), map, tag, seconds + START_SECONDS, options);
		await copyFile(join(server, "tf/console.log"), join(out, "console.log")).catch(() => undefined);
	} finally {
		await restoreServer(server);
	}
	const wanted = new RegExp(`\\[${tag}\\]|\\[AOT TRACE\\] (aot_${mode}|aot_objective|aot_wave_lost|aot_round_win|robot_goal|cp_)|^L .*(\\[SM\\]|error)|AOT: |AN ERROR HAS OCCURRED`, "i");
	console.log(log.split(/\r?\n/).filter((line) => wanted.test(line)).map((line) => line.slice(0, 400)).slice(0, 1500).join("\n"));
	const result = new RegExp(`\\[${tag}\\] RESULT (.*)`).exec(log)?.[1];
	const passed = / (ok|pass)=1/.test(result ?? "");
	console.log(`${passed ? "pass" : "FAIL"}  ${map}: ${result ?? "no result (see console.log)"}`);
	process.exitCode = passed ? 0 : 1;
}

if (import.meta.main) {
	await main(process.argv.slice(2)).catch((error) => {
		console.error(error instanceof Error ? error.message : String(error));
		process.exitCode = 2;
	});
}
