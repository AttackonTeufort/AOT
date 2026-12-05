// Every map built into TF2, for the "Next stops" board. The list, names, game
// modes and pictures come from the Team Fortress Wiki's "List of maps" page,
// checked against the maps a stock TF2 server ships, by
// scripts/vanilla-maps.ts (bun run maps:vanilla). Mann vs. Machine maps,
// training maps, itemtest and the background map are left out: AOT turns the
// others into Mann vs. Machine.

import data from "@/data/vanilla-maps.json";

/** The Team Fortress Wiki, credited for the map pictures. */
export const TF_WIKI_URL = "https://wiki.teamfortress.com";

/** One stock TF2 map, as scripts/vanilla-maps.ts writes it. */
export interface VanillaMap {
	/** The file name the game loads: "ctf_2fort". */
	map: string;
	/** The name players know it by, without the wiki's "(Arena)" tags: "2Fort". */
	name: string;
	/** Its game modes as the wiki names them: ["Attack/Defend", "Medieval Mode"]. */
	modes: string[];
	/** The file name's prefix: "ctf", "koth", "2koth". */
	prefix: string;
	/** When it shipped, as an ISO date; null when the wiki gives none. */
	added: string | null;
	/** True for a community-made map (italic on the wiki). */
	community: boolean;
	/** True when the wiki's list of maps has it; false for a map the stock
	 * server ships that the list leaves out. */
	listed: boolean;
	/** The map's page on the wiki. */
	wikiUrl: string;
	/** The picture under public/, or null when the wiki has none. */
	image: string | null;
	imageWidth: number | null;
	imageHeight: number | null;
	/** The picture's File: page on the wiki, for credit. */
	fileUrl: string | null;
}

export const VANILLA_MAPS: readonly VanillaMap[] = data;

/** A filter tab: one game mode family, by file name prefix. */
export interface MapKind {
	key: string;
	/** The game mode's name in TF2. */
	label: string;
	/** Short code for the board's flap tile: "KOTH". */
	code: string;
}

/** Game mode families by file name prefix, in the order the tabs show them. */
const KINDS: readonly MapKind[] = [
	{ code: "CTF", key: "ctf", label: "Capture the Flag" },
	{ code: "CP", key: "cp", label: "Control Point" },
	{ code: "TC", key: "tc", label: "Territorial Control" },
	{ code: "PL", key: "pl", label: "Payload" },
	{ code: "PLR", key: "plr", label: "Payload Race" },
	{ code: "KOTH", key: "koth", label: "King of the Hill" },
	{ code: "Arena", key: "arena", label: "Arena" },
	{ code: "SD", key: "sd", label: "Special Delivery" },
	{ code: "RD", key: "rd", label: "Robot Destruction" },
	{ code: "PD", key: "pd", label: "Player Destruction" },
	{ code: "Pass", key: "pass", label: "PASS Time" },
	{ code: "TOW", key: "tow", label: "Tug of War" },
	{ code: "HTF", key: "htf", label: "Hold the Flag" },
	{ code: "VSH", key: "vsh", label: "Versus Saxton Hale" },
	{ code: "ZI", key: "zi", label: "Zombie Infection" },
];

/** Prefixes that belong to other families: "2koth" is King of the Hill on
 * two points, "cppl" is an Attack/Defend map with a payload stage. */
const FAMILIES: Record<string, readonly string[]> = {
	"2koth": ["koth"],
	cppl: ["cp", "pl"],
};

/** The families a map is filed under. */
export function kindsOf(map: VanillaMap): readonly string[] {
	return FAMILIES[map.prefix] ?? [map.prefix];
}

/** The flap tile code for a map: "CTF", "2KOTH". */
export function codeOf(map: VanillaMap): string {
	const known = KINDS.find((kind) => kind.key === map.prefix);
	return known ? known.code : map.prefix.toUpperCase();
}

/** The tabs for the maps there are, in KINDS order; a family KINDS does not
 * know yet is named after its first map's game mode. */
export function mapKinds(maps: readonly VanillaMap[]): MapKind[] {
	const present = new Map<string, VanillaMap>();
	for (const map of maps) {
		for (const key of kindsOf(map)) {
			if (!present.has(key)) {
				present.set(key, map);
			}
		}
	}
	const known = KINDS.filter((kind) => present.has(kind.key));
	const unknown = [...present]
		.filter(([key]) => !KINDS.some((kind) => kind.key === key))
		.map(([key, map]) => ({
			code: key.toUpperCase(),
			key,
			label: map.modes[0] ?? key.toUpperCase(),
		}));
	return [...known, ...unknown];
}

/** Every game mode the maps are played in, by the wiki's names. */
export function gameModes(maps: readonly VanillaMap[]): string[] {
	return [...new Set(maps.flatMap((map) => map.modes))].sort();
}
