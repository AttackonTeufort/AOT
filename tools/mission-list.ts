// Reads the mission catalogue, addons/sourcemod/configs/aot/missions.cfg
// (written by tools/mission-catalog.ts): every mission an AOT server offers,
// and on which maps. Used by the checks of every mission on every map
// (tools/mission-matrix.ts, tools/host-check-sweep.ts, tools/mission-collect.ts).
//
//   "missions" { "<name>" { "label" ".." "tier" ".." "source" "aot|tf2"
//                           "waves" "7" "robots" "312" "tanks" "2" "map" "" } }

import { existsSync, readFileSync } from "node:fs";
import { join } from "node:path";

import { repoRoot } from "./aot-files";
import { block, get, type Kv, lower, parseKv, str } from "./popfile-kv";

/** Where the catalogue is, under a server's tf/ folder (and under the repo). */
export const CATALOGUE_FILE = "addons/sourcemod/configs/aot/missions.cfg";

export type CatalogueMission = {
	/** The name AOT_LoadMission takes. */
	name: string;
	label: string;
	tier: string;
	/** "aot": shipped in scripts/population; "tf2": a file inside TF2's own packages. */
	source: string;
	waves: number;
	robots: number;
	tanks: number;
	/** The one map the mission is made for; "" for every map. */
	map: string;
};

const whole = (kv: Kv, key: string) => {
	const value = Number.parseInt(str(get(kv, key)) ?? "", 10);
	return Number.isFinite(value) ? value : 0;
};

/** The catalogue's text, in the file's order. */
export function parseCatalogue(text: string): CatalogueMission[] {
	const { root } = parseKv(text);
	const missions = block(get(root, "missions")) ?? [];
	return missions.flatMap(([name, value]) => {
		const entry = block(value);
		if (!entry) return [];
		return [
			{
				label: str(get(entry, "label")) ?? "",
				map: lower(str(get(entry, "map")) ?? ""),
				name,
				robots: whole(entry, "robots"),
				source: lower(str(get(entry, "source")) ?? ""),
				tanks: whole(entry, "tanks"),
				tier: lower(str(get(entry, "tier")) ?? ""),
				waves: whole(entry, "waves"),
			},
		];
	});
}

/** The catalogue of a folder laid out like tf/ (this checkout by default); null when it has none yet. */
export function readCatalogue(path: string = join(repoRoot, CATALOGUE_FILE)): CatalogueMission[] | null {
	return existsSync(path) ? parseCatalogue(readFileSync(path, "utf8")) : null;
}

/** Whether a server offers the mission on a map: missions made for one map only there. */
export const isOffered = (mission: CatalogueMission, map: string) => mission.map === "" || mission.map === lower(map);
