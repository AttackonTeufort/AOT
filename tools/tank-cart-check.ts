// The Tank cart check (#99): how the payload cart comes back once the last Tank
// is gone.
//
//   bun tools/tank-cart-check.ts --server <srcds folder> --map <map> [--release <zip>]
//       [--out <folder>] [--port 27155]
//
// --server   a TF2 dedicated server with Metamod:Source and SourceMod, not
//            running; its own plugins are moved aside for the run.
// --release  a release's zip in place of the code checked out.
// --out      where the console log and the results go, default dist/tank-cart.
//
// It plays the mission adv_wormhole_wreck on the map with the test plugin
// (addons/sourcemod/scripting/tests/aot_tank_cart_test.sp) and prints the
// plugin's lines. Exit 0 when the cart faced along its track, was solid,
// rolled back and stuck nobody. Linux only: the sweep's lane runs it
// (tools/map-sweep-lane.sh with TANK_CART=1, .github/workflows/tank-hit.yml).

import { copyFile, mkdir } from "node:fs/promises";
import { join, resolve } from "node:path";
import { parseArgs } from "node:util";

import { installForCheck, restoreServer } from "./host-check-install";
import { COMPILERS, compilePlugin } from "./sourcemod";
import { buildRelease, missionSettings, play } from "./tank-hit-check";
import { releaseFiles } from "./win-check";

/** Seconds a run gets: the server's start and map, a mesh if the map has none, the plugin's own limit of 1400. */
const RUN_SECONDS = 2100;

async function main(): Promise<void> {
	const { values } = parseArgs({
		options: { map: { type: "string" }, out: { type: "string" }, port: { type: "string" }, release: { type: "string" }, server: { type: "string" } },
	});
	if (!values.server || !values.map) {
		throw new Error("--server <srcds folder> and --map <map> are required");
	}
	const server = resolve(values.server);
	const out = resolve(values.out ?? "dist/tank-cart");
	await mkdir(out, { recursive: true });

	const smx = join(out, "aot_tank_cart_test.smx");
	await compilePlugin(COMPILERS[0], "tests/aot_tank_cart_test.sp", smx);
	const files = await releaseFiles(values.release ? resolve(values.release) : await buildRelease(out), out);
	await missionSettings(files, out);
	files.push({ from: smx, to: "addons/sourcemod/plugins/aot_tank_cart_test.smx" });
	await installForCheck(server, files, true);
	let log = "";
	try {
		log = await play(server, Number(values.port ?? 27155), values.map, "TANKCART", RUN_SECONDS);
		await copyFile(join(server, "tf/console.log"), join(out, "console.log")).catch(() => undefined);
	} finally {
		await restoreServer(server);
	}
	const wanted = /\[TANKCART\]|^L .*(\[SM\]|error)|AOT: |AN ERROR HAS OCCURRED/i;
	console.log(log.split(/\r?\n/).filter((line) => wanted.test(line)).map((line) => line.slice(0, 400)).slice(0, 600).join("\n"));
	const result = /\[TANKCART\] RESULT (.*)/.exec(log)?.[1];
	const passed = result?.includes(" pass=1") ?? false;
	console.log(`${passed ? "pass" : "FAIL"}  ${values.map}: ${result ?? "no result (see console.log)"}`);
	process.exitCode = passed ? 0 : 1;
}

if (import.meta.main) {
	await main().catch((error) => {
		console.error(error instanceof Error ? error.message : String(error));
		process.exitCode = 2;
	});
}
