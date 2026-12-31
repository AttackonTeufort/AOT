// The host check's look at robot sizes (aot/robot_size.inc,
// github.com/AttackonTeufort/AOT/issues/29): a normal robot must never play
// at a giant's size, nor carry a size AOT remembered of a giant it was in an
// earlier life. AOT checks every normal robot after its spawn and out on the
// map, puts a wrong size right, and traces
//   [AOT TRACE] robot_size_bad map=<map> client=<n> scale=<s> remembered=<s> mission=<s>
// for each one, and at each wave's end
//   [AOT TRACE] robot_size_wave map=<map> wave=<n> normal=<n> bad=<n> giants=<n>
// One wrong size fails the check, even though AOT put it right: it means a
// giant's size reached a normal robot again. A size the map itself gave the
// robot that took its flag (ctf_crasher, cp_carrier) is traced as
// robot_size_map and does not count, as AOT gives the robot its own size back.
// A normal robot that AOT shrinks from that size instead stays too big for the
// rest of its life (github.com/AttackonTeufort/AOT/issues/163):
//   [AOT TRACE] robot_fit client=<n> from=<s> to=<s> map_size=1 where=<place>

export type SizeCount = { waves: number; normal: number; bad: number; giants: number };

/** Each map's robots over its waves, from the wave lines. */
export function readRobotSizes(log: string): Map<string, SizeCount> {
	const found = new Map<string, SizeCount>();
	for (const match of log.matchAll(/\[AOT TRACE\] robot_size_wave map=(\S+) wave=\d+ normal=(\d+) bad=(\d+) giants=(\d+)/g)) {
		const map = match[1] as string;
		const count = found.get(map) ?? { waves: 0, normal: 0, bad: 0, giants: 0 };
		count.waves++;
		count.normal += Number(match[2]);
		count.bad += Number(match[3]);
		count.giants += Number(match[4]);
		found.set(map, count);
	}
	return found;
}

/** The robot_size_bad lines, one for each normal robot AOT found at a wrong size. */
export function readBadSizes(log: string): string[] {
	return [...log.matchAll(/\[AOT TRACE\] robot_size_bad [^\r\n]*/g)].map((match) => match[0].slice("[AOT TRACE] ".length));
}

/** The robot_fit lines of normal robots shrunk from the size the map gave them, each with its map: the last one named before it. */
export function readMapSizeShrinks(log: string): { map: string; line: string }[] {
	const found: { map: string; line: string }[] = [];
	let map = "";
	for (const match of log.matchAll(/\[AOT TRACE\] robot_fit [^\r\n]* map_size=1 [^\r\n]*|\[HOSTCHECK\] [A-Z]+ map=(\S+)/g)) {
		if (match[1]) map = match[1];
		else found.push({ map, line: match[0].slice("[AOT TRACE] ".length) });
	}
	return found;
}

/** Prints each map's robot sizes and each wrong one; false when any normal robot had a wrong size. */
export function reportRobotSizes(log: string): boolean {
	const bad = readBadSizes(log);
	for (const line of bad.slice(0, 20)) console.log(`FAIL  ${line}`);
	const shrinks = readMapSizeShrinks(log);
	for (const { map, line } of shrinks.slice(0, 20)) console.log(`FAIL  ${map}, robot sizes: shrunk from the size of the map's flag, ${line}`);
	let ok = bad.length === 0 && shrinks.length === 0;
	for (const [map, { waves, normal, bad: wrong, giants }] of readRobotSizes(log)) {
		const failed = wrong > 0;
		const note = giants === 0 ? " (no giants, so nothing to carry over)" : "";
		console.log(
			`${failed ? "FAIL" : "pass"}  ${map}, robot sizes: ${normal - wrong} of ${normal} normal robots at their own size over ${waves} wave${waves === 1 ? "" : "s"}, ${giants} giants${note}`,
		);
		ok &&= !failed;
	}
	return ok;
}
