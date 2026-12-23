// The host check's look at the control points while no wave runs. Reads the
// [HOSTCHECK] LOCKED line of the check plugin (tests/aot_host_check/locked.inc):
// every point is locked until the wave begins, a player on one captures
// nothing, and once the wave runs each point shows its own lock again.

export type Locked = ReadonlyMap<string, number>;

/** Each map's report, by map. */
export function readLocked(log: string): Map<string, Locked> {
	const found = new Map<string, Locked>();
	for (const match of log.matchAll(/\[HOSTCHECK\] LOCKED map=(\S+) (.*)/g)) {
		found.set(
			match[1] as string,
			new Map((match[2] as string).trim().split(/\s+/).map((field) => [field.split("=")[0] as string, Number(field.split("=")[1])])),
		);
	}
	return found;
}

const count = (report: Locked, name: string): number => report.get(name) ?? -1;

export function lockedProblems(report: Locked): string[] {
	const problems: string[] = [];
	const points = count(report, "points");
	if (count(report, "first") > 0) problems.push(`${count(report, "first")} of ${points} points were open before wave 1`);
	if (count(report, "between") > 0) problems.push(`${count(report, "between")} of ${points} points were open between waves`);
	if (count(report, "took") > 0) problems.push("a point was being captured before wave 1");
	if (count(report, "wrong") > 0) problems.push(`${count(report, "wrong")} points did not get their own lock back as a wave began`);
	return problems;
}

export function lockedSummary(report: Locked): string {
	const later = count(report, "between") < 0 ? "" : " and between waves";
	const stood = count(report, "stood") > 0 ? "; a player on one captured nothing" : "";
	return `all ${count(report, "points")} locked before wave 1${later}${stood}`;
}

/** Prints each map with control points; whether they stayed locked until the wave began. */
export function reportLocked(log: string): boolean {
	let fine = true;
	for (const [map, report] of readLocked(log)) {
		const problems = lockedProblems(report);
		fine &&= problems.length === 0;
		console.log(problems.length > 0 ? `FAIL  ${map}, points before a wave: ${problems.join("; ")}` : `pass  ${map}, points before a wave: ${lockedSummary(report)}`);
	}
	return fine;
}
