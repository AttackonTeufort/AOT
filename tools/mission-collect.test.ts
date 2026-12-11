import { expect, test } from "bun:test";

import { collect, collectCsv, collectSummary, readLog } from "./mission-collect";

const lane = [
	"AM-LANE am1: 2 maps on 1 servers, 8 cpus",
	"AM am1 i0 | pass  ctf_2fort: mission int_big_apple_barricade, wave 1 started, 9 of 12 robots left their spawn (farthest 2100 units)",
	"AM am1 i0 | pass  ctf_2fort, map file and API: 0 listed, sm_aot_check ok",
	"AM am1 i0 | [HOSTCHECK] SWEEP map=ctf_2fort mission=adv_a result=pass waves=7/7 reason=ok",
	"AM am1 i0 | SWEEP map=ctf_2fort mission=adv_a result=fail waves=7/7 reason=the console said: Invalid Where argument 'x'",
	"AM am1 i0 | [HOSTCHECK] SWEEP map=ctf_2fort mission=adv_b result=pass waves=3/3 reason=ok",
	"AM am1 i0 | CRASH pl_upward mission=adv_b: the server stopped or hung on this map",
	"AM am1 i0 | CRASH koth_viaduct: the server stopped or hung on this map",
].join("\n");

test("a lane's log gives load and play rows; the host check's line wins over the plugin's", () => {
	const rows = readLog(lane);
	expect(rows.find((row) => row.mission === "adv_a")).toMatchObject({ check: "load", map: "ctf_2fort", result: "fail", waves: "7/7" });
	expect(rows.find((row) => row.mission === "adv_b" && row.map === "ctf_2fort")?.result).toBe("pass");
	expect(rows.find((row) => row.map === "pl_upward")).toMatchObject({ mission: "adv_b", result: "fail" });
	expect(rows.find((row) => row.check === "play")).toMatchObject({ map: "ctf_2fort", mission: "int_big_apple_barricade", result: "pass" });
	// A crash outside a sweep names no mission: it is the lane's business, not a pair's.
	expect(rows.some((row) => row.map === "koth_viaduct")).toBe(false);
});

test("a later log wins, and pairs no log has are left to run", () => {
	const rerun = "SWEEP map=ctf_2fort mission=adv_a result=pass waves=7/7 reason=ok";
	const rows = collect([lane, rerun], [{ map: "cp_dustbowl", mission: "adv_a" }, { map: "ctf_2fort", mission: "adv_a" }]);
	expect(rows.find((row) => row.mission === "adv_a" && row.map === "ctf_2fort")?.result).toBe("pass");
	expect(rows.find((row) => row.map === "cp_dustbowl")?.result).toBe("not run");
	expect(collectSummary(rows)[0]).toBe("load: 2 pass, 1 fail, 1 not run (4 pairs)");
	expect(collectCsv(rows).split("\n")[0]).toBe("mission,map,check,result,waves,detail");
});
