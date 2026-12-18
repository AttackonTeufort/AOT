// The host check's look at two things AOT tells or shows on every map:
//
// - The map's objective (aot/objective_info.inc), which other plugins read to
//   offer only tasks the map can have: on a payload map "payload", never
//   "bomb". Each map that ran as AOT must log it, and a map whose name says
//   its kind must agree with it.
// - Giants that leave their spawn room at normal size and grow outside it
//   (aot/giant_grow.inc, github.com/AttackonTeufort/AOT/issues/73). On a map
//   where giants spawned small, at least one must have grown back.

/** What a map's name prefix says it is played for; maps with other names are not checked. */
const PREFIX_OBJECTIVES: readonly (readonly [RegExp, string])[] = [
	[/^plr?_/, "payload"],
	[/^(ctf|sd)_/, "flag"],
	[/^koth_/, "hill"],
	[/^(cp|tc)_/, "points"],
	[/^mvm_/, "bomb"],
];

/** The objective name the map's prefix calls for, or null when the name does not tell. */
export function expectedObjective(map: string): string | null {
	return PREFIX_OBJECTIVES.find(([prefix]) => prefix.test(map))?.[1] ?? null;
}

/** The last objective AOT logged for each map. */
export function readObjectives(log: string): Map<string, string> {
	const found = new Map<string, string>();
	for (const match of log.matchAll(/AOT: the objective on (\S+) is (\w+) \(/g)) {
		found.set(match[1] as string, match[2] as string);
	}
	return found;
}

/** The maps that ran as AOT, from the check plugin's RESULT lines. */
export function readActiveMaps(log: string): string[] {
	return [...new Set([...log.matchAll(/\[HOSTCHECK\] RESULT map=(\S+) active=1/g)].map((match) => match[1] as string))];
}

/** Prints each AOT map's objective; false when one is missing or disagrees with the map's kind. */
export function reportObjective(log: string): boolean {
	const objectives = readObjectives(log);
	let ok = true;
	for (const map of readActiveMaps(log)) {
		const objective = objectives.get(map);
		const expected = expectedObjective(map);
		const failed = objective === undefined || (expected !== null && objective !== expected);
		const why = objective === undefined ? "AOT logged none" : expected === null ? "(the name does not tell)" : failed ? `the map is ${expected}` : "";
		console.log(`${failed ? "FAIL" : "pass"}  ${map}, objective: ${objective ?? "-"} ${why}`.trimEnd());
		ok &&= !failed;
	}
	return ok;
}

export type GiantGrowth = { small: number; outside: number; grew: number; forced: number };

/**
 * Giants made small in their spawn room, out of it still small (no room yet to grow), grown outside, and grown by
 * setting the size outright, by map.
 */
export function readGiantGrowth(log: string): Map<string, GiantGrowth> {
	const found = new Map<string, GiantGrowth>();
	const at = (map: string): GiantGrowth => {
		const counts = found.get(map) ?? { forced: 0, grew: 0, outside: 0, small: 0 };
		found.set(map, counts);
		return counts;
	};
	for (const match of log.matchAll(/\[AOT TRACE\] giant_small map=(\S+)/g)) at(match[1] as string).small += 1;
	for (const match of log.matchAll(/\[AOT TRACE\] giant_outside map=(\S+)/g)) at(match[1] as string).outside += 1;
	for (const match of log.matchAll(/AOT: .+? left its spawn room on (\S+); grows from/g)) at(match[1] as string).grew += 1;
	for (const match of log.matchAll(/\[AOT TRACE\] giant_grown map=(\S+) client=\d+ scale=([\d.]+) was=([\d.]+)/g)) {
		if (Math.abs(Number(match[2]) - Number(match[3])) > 0.01) at(match[1] as string).forced += 1;
	}
	return found;
}

/**
 * Prints each map with giants; false when a giant got out of its spawn room at normal size and none grew there. A
 * map whose giants never got out (the check ended the wave first) passes with a note.
 */
export function reportGiantGrow(log: string): boolean {
	let ok = true;
	for (const [map, { small, outside, grew, forced }] of readGiantGrowth(log)) {
		const failed = outside > 0 && grew === 0;
		const waited = outside > 0 ? `, ${outside} waited outside for room` : "";
		const note = forced > 0 ? `, ${forced} set outright after the growth` : "";
		const none = small > 0 && outside === 0 && grew === 0 ? " (none got out before the wave ended)" : "";
		console.log(
			`${failed ? "FAIL" : "pass"}  ${map}, giants: ${small} made normal size in the spawn room, ${grew} grew outside${waited}${note}${none}`,
		);
		ok &&= !failed;
	}
	return ok;
}
