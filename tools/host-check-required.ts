// The host check's look at the humans once the robots a wave needs are gone.
// Reads the [HOSTCHECK] SPARED line of the check plugin
// (tests/aot_host_check/required.inc). With the humans on BLU, TF2 kills
// BLU's players from then on until the wave is over; AOT keeps them alive.

export type Spared = ReadonlyMap<string, string>;

/** Each map's report, by map. */
export function readSpared(log: string): Map<string, Spared> {
	const found = new Map<string, Spared>();
	for (const match of log.matchAll(/\[HOSTCHECK\] SPARED map=(\S+) (.*)/g)) {
		found.set(match[1] as string, new Map((match[2] as string).trim().split(/\s+/).map((field) => field.split("=") as [string, string])));
	}
	return found;
}

/** What went wrong; empty when no human was killed by TF2. */
export function sparedProblems(report: Spared): string[] {
	const number = (name: string) => Number(report.get(name));
	const died = number("died");
	if (number("attack") === 0) return died === 0 ? [] : [`the world killed the human ${died} times`];
	if (number("support") === 0) return [];
	const problems: string[] = [];
	if (died !== 0) problems.push(`the world killed the human ${died} times once the robots the wave needs were gone`);
	if (number("seen") === 0) problems.push("the robots the wave needs were never all gone, so nothing was checked");
	else if (number("watch") > 0 && !(number("alive") > 0)) problems.push("the human was never alive in the watch");
	return problems;
}

export function sparedSummary(report: Spared): string {
	if (report.get("attack") === "0") return "the world never killed the human";
	if (report.get("support") === "0") return "wave 1 has no support robots, so nothing to check";
	if (report.get("watch") === "0") return "no support robot was left, so the wave ended at once and the human lived";
	return `the human lived on with ${report.get("left")} robots left (alive ${report.get("alive")} of ${report.get("watch")} seconds)`;
}

/** Prints each map that has a report; whether every human lived. */
export function reportSpared(log: string): boolean {
	let fine = true;
	for (const [map, report] of readSpared(log)) {
		const problems = sparedProblems(report);
		fine &&= problems.length === 0;
		console.log(problems.length > 0 ? `FAIL  ${map}, last needed robot: ${problems.join("; ")}` : `pass  ${map}, last needed robot: ${sparedSummary(report)}`);
	}
	return fine;
}
