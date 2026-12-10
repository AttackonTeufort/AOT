// The list of Workshop maps AOT supports out of the box
// (site/src/data/workshop-maps.json) and the rules it keeps: every entry a
// real Workshop item with its map's file name, no map twice, and no map that
// is built into TF2 already. Used by tools/workshop-maps.ts and the map file
// checks (tools/map-check.ts).

/** One Workshop map: its file name as the server loads it, the name players know, its Workshop item. */
export type WorkshopMap = { map: string; name: string; workshopId: string };

export const WORKSHOP_LIST = "site/src/data/workshop-maps.json";

/** The game modes AOT turns into Mann vs. Machine, by a map's file prefix. */
const PREFIXES = ["cp", "ctf", "koth", "pl", "plr"];

/** Version and variant tails map makers add: _rc6, _b18, _final1, _v4, _a2, _event, _winter. */
const TAIL = /_(?:rc\d*[a-z]?\d*|b\d+[a-z]?\d*|a\d+[a-z]?\d*|v\d+[a-z]?\d*|final\d*|pro|event|winter|snowy|night|halloween)$/;

/**
 * A map's name without its prefix and its version: "cp_gullywash_final1"
 * and "cp_gullywash_rc3" are both "gullywash". Two maps with the same one
 * are the same map in two versions.
 */
export function coreMapName(map: string): string {
	let core = map.toLowerCase().replace(/^[a-z0-9]+_/, "");
	for (let before = ""; before !== core; ) {
		before = core;
		core = core.replace(TAIL, "");
	}
	return core;
}

/** A name in lower case without spaces and marks: "Pride Rock" and "priderock" match. */
const plain = (name: string) => name.toLowerCase().replace(/[^a-z0-9]/g, "");

/** What is wrong with the list, given the maps built into TF2. Empty when nothing is. */
export function workshopProblems(maps: readonly WorkshopMap[], builtIn: readonly { map: string; name: string }[]): string[] {
	const problems: string[] = [];
	const builtInCores = new Map(builtIn.map((entry) => [coreMapName(entry.map), entry.map]));
	const builtInNames = new Map(builtIn.map((entry) => [plain(entry.name), entry.map]));
	const seenMaps = new Set<string>();
	const seenIds = new Set<string>();
	for (const entry of maps) {
		const label = entry.map || entry.workshopId || "an entry";
		if (!/^[a-z0-9_]+$/.test(entry.map) || !PREFIXES.includes(entry.map.split("_")[0] as string)) {
			problems.push(`${label}: the file name must be lower case and start with ${PREFIXES.map((prefix) => `${prefix}_`).join(", ")}`);
		}
		if (!/^[1-9]\d{5,11}$/.test(entry.workshopId)) problems.push(`${label}: ${entry.workshopId} is not a Workshop item number`);
		if (!entry.name.trim()) problems.push(`${label}: no name`);
		if (seenMaps.has(entry.map)) problems.push(`${label}: on the list twice`);
		if (seenIds.has(entry.workshopId)) problems.push(`${label}: Workshop item ${entry.workshopId} is on the list twice`);
		seenMaps.add(entry.map);
		seenIds.add(entry.workshopId);
		const sameFile = builtInCores.get(coreMapName(entry.map));
		if (sameFile !== undefined) problems.push(`${label}: TF2 has this map built in already, as ${sameFile}`);
		const sameName = builtInNames.get(plain(entry.name));
		if (sameName !== undefined && sameName !== sameFile) problems.push(`${label}: TF2 has a map named ${entry.name} built in already (${sameName})`);
	}
	return problems;
}

/** The file names of the Workshop maps on the list. */
export async function workshopMapNames(root: string): Promise<Set<string>> {
	const maps = (await Bun.file(`${root}/${WORKSHOP_LIST}`).json()) as WorkshopMap[];
	return new Set(maps.map((entry) => entry.map));
}
