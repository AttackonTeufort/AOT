// More of the Attack on Teufort page's words: each stop's mission and the
// server owner's kit. Every number here comes from the plugin's own files
// (lib/aot-data.ts).

import { AOT_ROUTES, type AotRouteDefinition, wavePlans } from "@/lib/aot-data";

/** The tour stop ids against TF2's map names. */
export const STOP_MAPS: Record<string, string> = {
	"2fort": "ctf_2fort",
	badlands: "cp_badlands",
	foundry: "cp_foundry",
	upward: "pl_upward",
	viaduct: "koth_viaduct",
};

interface StopMission {
	difficulty: string;
	robots: number;
	route: AotRouteDefinition;
	/** Each wave: the robots that must die (not counting Tanks and bosses),
	 * its Tanks and bosses, and every kind of robot it sends. */
	waves: { bosses: number; kinds: string[]; robots: number }[];
}

const CLASS_NAMES: Record<string, string> = {
	demo: "Demoman",
	engineer: "Engineer",
	heavy: "Heavy",
	medic: "Medic",
	pyro: "Pyro",
	scout: "Scout",
	sentry_buster: "Sentry Buster",
	sniper: "Sniper",
	soldier: "Soldier",
	spy: "Spy",
	tank: "Tank",
};

/** A kind of robot as the wave strip shows it: its wave bar icon, whether
 * it is a giant (TF2's red tile) and its name. "heavy_giant" is the Heavy's
 * icon on a red tile, "Giant Heavy". */
export function robotKind(kind: string): { giant: boolean; icon: string; name: string } {
	const giant = kind.endsWith("_giant");
	const icon = giant ? kind.slice(0, -"_giant".length) : kind;
	const name = CLASS_NAMES[icon] ?? icon;
	return { giant, icon, name: giant ? `Giant ${name}` : name };
}

const DIFFICULTY: Record<string, string> = {
	adv: "Advanced",
	exp: "Expert",
	int: "Intermediate",
};

/** The AOT mission a stop runs, with its waves read from the mission file. */
export function stopMission(stopId: string): StopMission | null {
	const route = AOT_ROUTES.find((item) => item.mapId === STOP_MAPS[stopId]);
	if (!route) {
		return null;
	}
	const plans = wavePlans(route.popfile) ?? [];
	const waves = plans
		.filter((plan) => plan.robots > 0 || plan.bosses > 0)
		.map((plan) => ({ bosses: plan.bosses, kinds: plan.kinds, robots: plan.robots }));
	const tier = route.popfile.split("_")[2] ?? "";
	return {
		difficulty: DIFFICULTY[tier] ?? "Mission",
		robots: waves.reduce((sum, wave) => sum + wave.robots, 0),
		route,
		waves,
	};
}

export const HOST_FILES: [string, string][] = [
	["plugins/aot.smx", "The plugin, for SourceMod 1.12 or newer."],
	[
		"configs/aot/maps/<map>.ini",
		"Optional, one per map: missions of its own, hand-placed robot spawns, and map parts to remove.",
	],
	["configs/aot/missions.cfg", "The mission list that maps and votes pick from."],
	["translations/<language>/aot.phrases.txt", "What players read, in their own language."],
	["cfg/sourcemod/aot.cfg", "The settings."],
	["scripts/population/*.pop", "The missions and their shared templates."],
	["scripting/include/aot.inc", "The API, for plugins built on top."],
];
