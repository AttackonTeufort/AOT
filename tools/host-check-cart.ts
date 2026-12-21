// The host check's look at the cart on every payload map
// (github.com/AttackonTeufort/AOT/issues/72): AOT must see the map's cart and
// send the robots to it.
//
// - The round line (aot/map_mode_round.inc) counts the carts that are on, those
//   of no team too: most payload maps give their watcher no team, and a count of
//   RED's and BLU's alone read 0 on pl_embargo, pl_badwater and the rest. A
//   payload map whose every round line counts 0 carts on lost its cart.
// - The robots' goal (aot/objective.inc): on a payload map that ran as AOT the
//   robots must have gone for the cart at least once.

import { expectedObjective, readActiveMaps } from "./host-check-objective";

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
