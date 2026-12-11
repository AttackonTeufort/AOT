// AOT's own facts for the site: the maps it runs, each map's mission and the
// robots in every wave. All of it is read from the plugin's files by
// scripts/missions.ts (the map files and scripts/population), so the page
// always matches what this repo ships. Only the one-line objective per map is
// written here.

import generated from "@/data/missions.generated.json";

export interface AotRouteDefinition {
	label: string;
	mapId: string;
	/** What the defenders do on this map, in one line. */
	objective: string;
	popfile: string;
	/** adv, exp, int or norm; "" when the name has none. */
	tier: string;
	waves: number;
}

/** One wave as scripts/missions.ts read it. */
export interface WavePlan {
	/** Tanks and bosses. */
	bosses: number;
	/** Robots that must die, not counting Tanks and bosses. */
	robots: number;
	/** Every kind of robot the wave sends: "scout", "heavy_giant",
	 * "sentry_buster", "tank" (scripts/mission-locals.ts). */
	kinds: string[];
}

const OBJECTIVES: Record<string, string> = {
	cp_badlands: "Hold the control points through the breach",
	cp_foundry: "Keep the Foundry line from collapsing",
	ctf_2fort: "Break the two-fort crossfire before the core falls",
	koth_viaduct: "Own the point while the invasion escalates",
	pl_upward: "Stop the payload route from being overrun",
};

const MISSIONS = generated.missions;

/** A map file AOT ships: missions it lists and robot spawns placed by hand. */
export interface AotMapFile {
	map: string;
	missions: number;
	spawns: number;
}

/** Every map file in configs/aot/maps, by name. */
export const AOT_MAP_FILES: readonly AotMapFile[] = generated.maps;

/** The mission every map without one of its own runs (aot_default_mission):
 * its name, tier (adv, exp, int or norm) and number of waves. */
export const AOT_DEFAULT_MISSION = {
	label: generated.defaultMission.label,
	popfile: generated.defaultMission.popfile,
	tier: generated.defaultMission.tier,
	waves: generated.defaultMission.waves.length,
} as const;

/** The mission list a server offers with !mission and the vote
 * (configs/aot/missions.cfg): everyMap missions on any map, aot of AOT's own
 * and tf2 of Valve's, and forOneMap more that belong to one map. */
export const AOT_CATALOGUE = generated.catalogue;

export const AOT_ROUTES: readonly AotRouteDefinition[] = MISSIONS.map(
	(mission) => ({
		label: mission.label,
		mapId: mission.mapId,
		objective: OBJECTIVES[mission.mapId] ?? "Hold the line",
		popfile: mission.popfile,
		tier: mission.tier,
		waves: mission.waves.length,
	})
);

/** The mission's waves, by the name its map file gives it. Null for one AOT does not run. */
export function wavePlans(popfile: string): readonly WavePlan[] | null {
	const key = popfile.toLowerCase().replace(/\.pop$/, "");
	return MISSIONS.find((mission) => mission.popfile === key)?.waves ?? null;
}

/** The maps whose mission sends this kind of robot ("scout", "heavy_giant",
 * "sentry_buster", "tank"), as scripts/mission-locals.ts read them. */
export function robotMaps(robot: string): string[] {
	return MISSIONS.filter((mission) => mission.locals.includes(robot)).map(
		(mission) => mission.mapId
	);
}
