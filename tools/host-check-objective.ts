// The host check's look at three things AOT tells or shows on every map:
//
// - The map's objective (aot/objective_info.inc), which other plugins read to
//   offer only tasks the map can have: on a payload map "payload", never
//   "bomb". Each map that ran as AOT must log it, and a map whose name says
//   its kind must agree with it.
// - The cart on every payload map (github.com/AttackonTeufort/AOT/issues/72).
//   The round line (aot/map_mode_round.inc) counts the carts that are on,
//   those of no team too: most payload maps give their watcher no team, and a
//   count of RED's and BLU's alone read 0 on pl_embargo, pl_badwater and the
//   rest. A payload map whose every round line counts 0 carts on lost its
//   cart, and on one that ran as AOT the robots must have gone for the cart.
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

export type GiantGrowth = { small: number; outside: number; waits: number; grew: number; forced: number };

/**
 * Giants made small in their spawn room, out of it still small (no room yet to grow), still so 10 seconds later, grown
 * outside, and grown by setting the size outright, by map.
 */
export function readGiantGrowth(log: string): Map<string, GiantGrowth> {
	const found = new Map<string, GiantGrowth>();
	const at = (map: string): GiantGrowth => {
		const counts = found.get(map) ?? { forced: 0, grew: 0, outside: 0, small: 0, waits: 0 };
		found.set(map, counts);
		return counts;
	};
	for (const match of log.matchAll(/\[AOT TRACE\] giant_small map=(\S+)/g)) at(match[1] as string).small += 1;
	for (const match of log.matchAll(/\[AOT TRACE\] giant_outside map=(\S+)/g)) at(match[1] as string).outside += 1;
	for (const match of log.matchAll(/\[AOT TRACE\] giant_waits map=(\S+)/g)) at(match[1] as string).waits += 1;
	for (const match of log.matchAll(/AOT: .+? left its spawn room on (\S+); grows from/g)) at(match[1] as string).grew += 1;
	for (const match of log.matchAll(/\[AOT TRACE\] giant_grown map=(\S+) client=\d+ scale=([\d.]+) was=([\d.]+)/g)) {
		if (Math.abs(Number(match[2]) - Number(match[3])) > 0.01) at(match[1] as string).forced += 1;
	}
	return found;
}

/**
 * A giant shrunk out on the map grows back once a life (aot/fit.inc, AOT_FIT_FIELD_REGROWS); after that it can only
 * shrink on down its sizes (1.3, then 1.0). More shrinks than this in one life is the loop of issue #93: grow back,
 * wedge at the next narrow place, shrink again.
 */
export const MAX_FIELD_SHRINKS = 3;

/** The most shrinks out on the map one giant got in one life, by map (trace robot_field_shrink). */
export function readFieldShrinks(log: string): Map<string, number> {
	const found = new Map<string, number>();
	for (const match of log.matchAll(/\[AOT TRACE\] robot_field_shrink map=(\S+) client=\d+ count=(\d+)/g)) {
		const map = match[1] as string;
		found.set(map, Math.max(found.get(map) ?? 0, Number(match[2])));
	}
	return found;
}

/** Prints the most shrinks out on the map a giant got in one life, by map; false when one got more than the cap. */
export function reportFieldShrinks(log: string): boolean {
	let ok = true;
	for (const [map, most] of readFieldShrinks(log)) {
		const failed = most > MAX_FIELD_SHRINKS;
		console.log(`${failed ? "FAIL" : "pass"}  ${map}, a giant shrank out on the map at most ${most} times in one life (cap ${MAX_FIELD_SHRINKS})`);
		ok &&= !failed;
	}
	return ok;
}

/**
 * Prints each map with giants; false when a giant was out of its spawn room at normal size for 10 seconds and none grew
 * there, or one shrank out on the map more often than the cap (reportFieldShrinks). A map whose giants never got out, or
 * had just stepped out (the check ended the wave first), passes with a note.
 */
export function reportGiantGrow(log: string): boolean {
	let ok = reportFieldShrinks(log);
	for (const [map, { small, outside, waits, grew, forced }] of readGiantGrowth(log)) {
		const failed = waits > 0 && grew === 0;
		const waited = outside > 0 ? `, ${outside} stepped out with no room yet, ${waits} waited 10 s for it` : "";
		const note = forced > 0 ? `, ${forced} set outright after the growth` : "";
		const none = small > 0 && waits === 0 && grew === 0 ? " (none was out for long before the wave ended)" : "";
		console.log(
			`${failed ? "FAIL" : "pass"}  ${map}, giants: ${small} made normal size in the spawn room, ${grew} grew outside${waited}${note}${none}`,
		);
		ok &&= !failed;
	}
	return ok;
}

/** The payload maps where AOT sent the robots to the cart. */
export function readCartGoals(log: string): Set<string> {
	return new Set([...log.matchAll(/AOT: the robots on (\S+) go for the cart \(/g)].map((match) => match[1] as string));
}

/** The most carts AOT counted on in any round line, by map. */
export function readRoundCarts(log: string): Map<string, number> {
	const found = new Map<string, number>();
	for (const match of log.matchAll(/AOT: (\S+) round \d+: plays .*? (\d+) carts on \(/g)) {
		const map = match[1] as string;
		found.set(map, Math.max(found.get(map) ?? 0, Number(match[2])));
	}
	return found;
}

/** Prints each payload map that ran as AOT; false when AOT counted no cart on in any round or never sent the robots to it. */
export function reportCartGoal(log: string): boolean {
	const goals = readCartGoals(log);
	const carts = readRoundCarts(log);
	let ok = true;
	for (const map of readActiveMaps(log).filter((name) => expectedObjective(name) === "payload")) {
		const most = carts.get(map);
		const problems = [
			...(most === 0 ? ["no round counted a cart on"] : []),
			...(goals.has(map) ? [] : ["the robots never went for the cart"]),
		];
		const counted = most === undefined ? "no round line" : `at most ${most} carts on in a round`;
		console.log(problems.length > 0 ? `FAIL  ${map}, cart: ${problems.join("; ")}` : `pass  ${map}, cart: the robots went for it, ${counted}`);
		ok &&= problems.length === 0;
	}
	return ok;
}
