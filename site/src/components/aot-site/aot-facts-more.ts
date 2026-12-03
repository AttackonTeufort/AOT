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

export interface StopMission {
	difficulty: string;
	robots: number;
	route: AotRouteDefinition;
	/** Robots per wave that must die, not counting Tanks and bosses. */
	waves: { robots: number }[];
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
		.filter((plan) => plan.robots > 0)
		.map((plan) => ({ robots: plan.robots }));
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
		"One file per map: its missions, hand-placed robot spawns, and map parts to remove.",
	],
	["cfg/sourcemod/aot.cfg", "The settings."],
	["scripts/population/*.pop", "The missions and their shared templates."],
	["scripting/include/aot.inc", "The API, for plugins built on top."],
];
