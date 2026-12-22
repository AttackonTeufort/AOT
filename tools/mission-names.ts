// The names a server's mission menu shows, by the plugin's rule
// (scripting/aot/mission_names.inc): each mission of a map once.
//
//   - on the map a copy is made for, only that copy
//   - on a payload map, the version with Tanks, marked "[Tanks]", and the one without
//   - on every other map, where each Tank comes as a giant, one version: AOT's
//
// tools/mission-catalog.ts fails when two missions of a map would still read
// the same, so change both files together.

import type { MapFile } from "./map-files";
import type { CatalogMission } from "./mission-catalog";

export const TANKS_MARK = " [Tanks]";

export type ShownMission = CatalogMission & { listed: boolean };

const letters = (label: string) => label.toLowerCase().replaceAll(/[^a-z0-9]/g, "");
const same = (one: CatalogMission, other: CatalogMission) => one.label.toLowerCase() === other.label.toLowerCase() && one.tier === other.tier;

/** A mission of AOT's with the name of one of TF2's takes TF2's spelling: "Cpu Slaughter" is "CPU Slaughter". */
export function tf2Spelling(missions: readonly CatalogMission[]): CatalogMission[] {
	const spelling = new Map(missions.filter((mission) => mission.source === "tf2").map((mission) => [letters(mission.label), mission.label]));
	return missions.map((mission) => ({ ...mission, label: spelling.get(letters(mission.label)) ?? mission.label }));
}

/** The missions a map's file lists, then the catalogue's, each name once (GetAotAvailableMissions). */
function availableMissions(missions: readonly CatalogMission[], map: string, listed: readonly string[]): ShownMission[] {
	const byName = new Map(missions.map((mission) => [mission.name.toLowerCase(), mission]));
	const seen = new Set<string>();
	const available: ShownMission[] = [];
	for (const name of listed) {
		const lowered = name.toLowerCase();
		const template = map !== "" && lowered.startsWith(`${map}_`) ? lowered.slice(map.length + 1) : lowered;
		const known = byName.get(lowered) ?? byName.get(template) ?? { label: name, map, name, robots: 0, source: "aot" as const, tanks: 0, tier: "", waves: 0 };
		available.push({ ...known, listed: true, name });
		seen.add(lowered).add(template);
	}
	for (const mission of missions) {
		if ((mission.map === "" || mission.map === map) && !seen.has(mission.name.toLowerCase())) {
			available.push({ ...mission, listed: false });
		}
	}
	return available;
}

/** Whether a list shows other and not mission, two versions of one mission (IsAotTwinShown). */
function isTwinShown(other: ShownMission, mission: ShownMission, first: boolean, carts: boolean): boolean {
	const own = (one: ShownMission) => one.listed || one.map !== "";
	if (own(other) !== own(mission)) return own(other);
	if (other.tanks > 0 !== mission.tanks > 0) return !carts && other.tanks === 0;
	if (other.source !== mission.source) return other.source === "aot";
	return first;
}

/** What the menu of a map lists; carts: a payload map, the only kind Tanks come to. */
export function shownMissions(missions: readonly CatalogMission[], map: string, listed: readonly string[], carts: boolean): ShownMission[] {
	const available = availableMissions(missions, map, listed);
	return available.filter((mission, index) => !available.some((other, at) => at !== index && same(other, mission) && isTwinShown(other, mission, at < index, carts)));
}

/** The name players read (FormatAotEntryLabel). */
export const shownName = (mission: CatalogMission, carts: boolean) => `${mission.label}${carts && mission.tanks > 0 ? TANKS_MARK : ""}`;

/**
 * What would leave a player guessing: two missions of one map under one name,
 * on any map with a file or a mission of its own and on a map with neither;
 * and a version the menu leaves out though its waves are not the same.
 */
export function nameProblems(missions: readonly CatalogMission[], files: readonly Pick<MapFile, "map" | "missions">[]): string[] {
	const problems = new Set<string>();
	const everywhere = missions.filter((mission) => mission.map === "");
	for (const [index, mission] of everywhere.entries()) {
		const twin = everywhere.slice(0, index).find((other) => same(other, mission));
		if (twin && (twin.waves !== mission.waves || twin.robots !== mission.robots)) {
			problems.add(`${twin.name} and ${mission.name} are both "${mission.label}" but their waves differ: say how in the label`);
		}
	}
	const listed = new Map(files.map((file) => [file.map, file.missions]));
	const maps = new Set(["", ...listed.keys(), ...missions.map((mission) => mission.map)]);
	for (const map of maps) {
		for (const carts of [false, true]) {
			const names = new Map<string, string>();
			for (const mission of shownMissions(missions, map, listed.get(map) ?? [], carts)) {
				const name = shownName(mission, carts);
				const before = names.get(name.toLowerCase());
				if (before) problems.add(`${map || "any map"}${carts ? " with a cart" : ""}: ${before} and ${mission.name} are both "${name}"`);
				names.set(name.toLowerCase(), mission.name);
			}
		}
	}
	return [...problems];
}
