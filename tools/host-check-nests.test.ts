import { expect, test } from "bun:test";

import { nestProblems, nestSummary, readNests } from "./host-check-nests";

const line = (map: string, fields: string) => `[HOSTCHECK] NESTS map=${map} ${fields}`;
const good = "nests=6 paired=6 in_spawn=0 near_red=1410 near_blu=980 engineers=1 sentries=1 teleporters=1";

test("reads each map's nests from the console, the last line winning", () => {
	const log = [
		"L 12/14/2026 - 09:00:00: noise",
		line("pl_upward", "nests=1 paired=1 in_spawn=0 near_red=1 near_blu=1 engineers=0 sentries=0 teleporters=0"),
		line("pl_upward", good),
		line("ctf_2fort", "nests=4 paired=4 in_spawn=0 near_red=1300 near_blu=1250 engineers=0 sentries=0 teleporters=0"),
	].join("\r\n");
	const found = readNests(log);
	expect([...found.keys()]).toEqual(["pl_upward", "ctf_2fort"]);
	expect(found.get("pl_upward")).toEqual({
		areas: 0,
		engineers: 1,
		inSpawn: 0,
		nearBlu: 980,
		nearRed: 1410,
		nests: 6,
		noRoom: 0,
		paired: 6,
		sentries: 1,
		teleporters: 1,
	});
});

test("good nests have no problem and read as one line", () => {
	const nests = readNests(line("pl_upward", good)).get("pl_upward");
	expect(nestProblems("pl_upward", nests)).toEqual([]);
	if (nests === undefined) throw new Error("no nests read");
	expect(nestSummary(nests)).toBe(
		"6 nests, none in a spawn room (closest 1410 units from a RED spawn, 980 from a BLU one), 1 robot Engineers built up to 1 sentries and 1 teleporters"
	);
});

test("a mesh of a few areas needs no nest", () => {
	const zero = "nests=0 paired=0 in_spawn=0 near_red=0 near_blu=0 engineers=0 sentries=0 teleporters=0";
	const tiny = readNests(line("vsh_skirmish", `${zero} areas=1`)).get("vsh_skirmish");
	expect(nestProblems("vsh_skirmish", tiny)).toEqual([]);
	if (tiny === undefined) throw new Error("no nests read");
	expect(nestSummary(tiny)).toBe("none, the map's navigation mesh has only 1 areas");
	const big = readNests(line("koth_slime", `${zero} areas=900`)).get("koth_slime");
	expect(nestProblems("koth_slime", big)).toEqual(["AOT made no nest"]);
});

test("names nests missing, unpaired, in a spawn room, or an Engineer that built nothing", () => {
	const none = readNests(line("ctf_2fort", "nests=0 paired=0 in_spawn=0 near_red=0 near_blu=0 engineers=0 sentries=0 teleporters=0"));
	expect(nestProblems("ctf_2fort", none.get("ctf_2fort"))).toEqual(["AOT made no nest"]);
	expect(nestProblems("mvm_decoy", none.get("ctf_2fort"))).toEqual([]);
	const bad = readNests(line("pl_upward", "nests=3 paired=2 in_spawn=1 near_red=10 near_blu=900 engineers=2 sentries=0 teleporters=0"));
	expect(nestProblems("pl_upward", bad.get("pl_upward"))).toEqual([
		"1 of 3 nests lack a sentry or teleporter hint",
		"1 nest hints stand in a spawn room",
		"2 robot Engineers came and built no sentry",
	]);
	const stuck = readNests(line("koth_slime", `${good} areas=0 no_room=1`)).get("koth_slime");
	expect(nestProblems("koth_slime", stuck)).toEqual(["1 of 6 nests have no room for an Engineer"]);
	expect(nestProblems("mvm_decoy", stuck)).toEqual([]);
	expect(nestProblems("pl_upward", undefined)).toEqual(["no report on the robot Engineers' nests"]);
});
