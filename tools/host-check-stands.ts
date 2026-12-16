// The host check's look at robots that stood in their spawn room until AOT
// moved them out (aot/stuck.inc). One or two can be wedged in a corner; many
// at once means that the way out is closed to them, and players see a wave
// that starts half a minute late. Spies do not count: TF2 keeps them in there
// until it finds a hidden place near a player, and the check has one player.

/** This many on one map is a closed way out, not a wedged robot. */
const STANDS_FAIL = 5;

/** How many robots AOT had to move out of their spawn room, by map. */
export function readStands(log: string): Map<string, number> {
	const found = new Map<string, number>();
	for (const match of log.matchAll(/AOT: (.+?) stood in its spawn room on (\S+); moved from/g)) {
		if (/spy/i.test(match[1] as string)) continue;
		const map = match[2] as string;
		found.set(map, (found.get(map) ?? 0) + 1);
	}
	return found;
}

/** Prints each map where robots stood; false when many did. */
export function reportStands(log: string): boolean {
	let ok = true;
	for (const [map, count] of readStands(log)) {
		const failed = count >= STANDS_FAIL;
		console.log(`${failed ? "FAIL" : "note"}  ${map}, spawn room: AOT had to move ${count} robots out`);
		ok &&= !failed;
	}
	return ok;
}
