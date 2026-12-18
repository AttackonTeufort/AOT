// The host check's BLU setup gates, with the humans attacking as BLU
// (tests/aot_host_check/gates.inc): on a map with gates the doors that the
// round timer's OnSetupFinished opens stay shut while a wave waits and while
// it begins, and open a few seconds into the wave (AOT's blu_gates.inc).

export type Gates = ReadonlyMap<string, string>;

/** Each map's waves, by map: the fields of its [HOSTCHECK] GATES lines. */
export function readGates(log: string): Map<string, Gates[]> {
	const found = new Map<string, Gates[]>();
	for (const match of log.matchAll(/\[HOSTCHECK\] GATES map=(\S+) (.*)/g)) {
		const fields = new Map((match[2] as string).trim().split(/\s+/).map((field) => field.split("=") as [string, string]));
		found.set(match[1] as string, [...(found.get(match[1] as string) ?? []), fields]);
	}
	return found;
}

/** What went wrong in one wave; a map with no gates has nothing to hold. */
export function gatesProblems(gates: Gates): string[] {
	const number = (name: string) => Number(gates.get(name));
	const wave = `wave ${gates.get("wave")}`;
	if (number("gates") === 0) return [];
	const problems: string[] = [];
	if (number("looks") === 0) problems.push(`${wave}: the gates were not looked at between waves`);
	if (number("open_between") > 0) problems.push(`${wave}: ${number("open_between")} of ${number("gates")} gates were open between waves`);
	if (number("open_at_start") > 0) problems.push(`${wave}: ${number("open_at_start")} gates were open as the wave began`);
	if (!(number("open_after") > 0)) problems.push(`${wave}: no gate was open a few seconds into the wave`);
	return problems;
}

/** Prints each map that ran it; whether every wave of every map kept its gates right. */
export function reportGates(log: string): boolean {
	let fine = true;
	for (const [map, waves] of readGates(log)) {
		const problems = waves.flatMap(gatesProblems);
		fine &&= problems.length === 0;
		const first = waves[0] as Gates;
		const count = Number(first.get("gates"));
		const good = count === 0 ? "no gate doors, nothing to hold" : `${count} gates (${first.get("names")}) shut between ${waves.length} waves and at their start, open in each wave`;
		console.log(problems.length > 0 ? `FAIL  ${map}, BLU gates: ${problems.join("; ")}` : `pass  ${map}, BLU gates: ${good}`);
	}
	return fine;
}
