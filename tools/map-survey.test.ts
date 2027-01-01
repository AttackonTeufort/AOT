// Where tools/map-survey.ts says the robots come out, on maps made up here.
//
//   bun test tools

import { expect, test } from "bun:test";

import type { BspEntity, BspFile } from "./bsp";
import { parseMapFile } from "./map-files";
import { surveyBsp } from "./map-survey";

const entity = (classname: string, keys: Record<string, string>): BspEntity => ({ classname, pairs: Object.entries(keys) });
const bsp = (...entities: BspEntity[]): BspFile => ({ entities, mapRevision: 1, models: [], version: 20 });
const origins = (file: BspFile, text = "") => surveyBsp("cp_x", file, parseMapFile("cp_x", text)).robotSpawns.points.map((point) => point.origin);

const redSpawn = entity("info_player_teamspawn", { TeamNum: "2", origin: "900 0 0" });

test("blu lines under [starts] take the place of BLU's spawn points", () => {
	const map = bsp(redSpawn, entity("info_player_teamspawn", { TeamNum: "3", origin: "1 0 0" }));
	expect(origins(map)).toEqual([[1, 0, 0]]);
	expect(origins(map, "[starts]\nblu = 5 6 7 90\nblu = 8 9 10\nred = 1 1 1\n")).toEqual([
		[5, 6, 7],
		[8, 9, 10],
	]);
});

test("spawn points that go with a control point: BLU's in the round played first, else the one farthest from RED's", () => {
	const point = (name: string, owner: string, x: number) => entity("team_control_point", { origin: `${x} 0 0`, point_default_owner: owner, targetname: name });
	const spawn = (owner: string, x: number) => entity("info_player_teamspawn", { TeamNum: "0", controlpoint: owner, origin: `${x} 0 0` });
	const map = [redSpawn, point("far", "3", 0), point("near", "3", 500), point("red", "2", 800), spawn("far", 10), spawn("near", 510)];
	const round = (names: string, priority: string) => entity("team_control_point_round", { cpr_cp_names: names, cpr_priority: priority });
	expect(origins(bsp(...map))).toEqual([[10, 0, 0]]);
	expect(origins(bsp(...map, round("far near", "9"), round("near red", "1"), round("far red", "1")))).toEqual([[510, 0, 0]]);
});
