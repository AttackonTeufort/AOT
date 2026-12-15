// The host check's intel part: TF2's HUD draws an intel icon for every flag a
// player's game has that is switched on, so AOT keeps an intel nobody carries,
// and its own marker for the robots, from players (marker_hide.inc). Reads the
// [HOSTCHECK] INTEL line of the check plugin (tests/aot_host_check/intel.inc),
// which looks at every flag ten times a second for the whole map.

export type Intel = {
	carried: number;
	flag: string;
	flags: number;
	missed: number;
	shown: number;
};

/** Seconds a flag may be on the HUD after a carry ends, or a carried one off it: the next frames. */
const SLACK = 0.3;

/** Each map's last report, by map. */
export function readIntel(log: string): Map<string, Intel> {
	const found = new Map<string, Intel>();
	const pattern = /\[HOSTCHECK\] INTEL map=(\S+) flags=(\d+) carried=([\d.]+) missed=([\d.]+) shown=([\d.]+) flag=(\S+)/g;
	for (const match of log.matchAll(pattern)) {
		const [flags, carried, missed, shown] = match.slice(2, 6).map(Number);
		found.set(match[1] as string, { carried: carried ?? 0, flag: match[6] as string, flags: flags ?? 0, missed: missed ?? 0, shown: shown ?? 0 });
	}
	return found;
}

/** What is wrong with the intel icons of a map; empty when they are fine. */
export function intelProblems(report: Intel | undefined): string[] {
	if (report === undefined) return ["no report on the intel"];
	const problems: string[] = [];
	if (report.shown > SLACK) problems.push(`${report.flag} was on every player's HUD for ${report.shown} s with nobody carrying it`);
	if (report.missed > SLACK) problems.push(`an intel players need (carried, or theirs to take) was missing from their HUD for ${report.missed} s`);
	return problems;
}

/** One line for a map whose intel icons are fine. */
export function intelSummary(report: Intel): string {
	if (report.flags === 0) return "no intel and no marker on the map";
	const carried = report.carried > 0 ? `, on the HUD only for the ${report.carried} s one was carried` : ", never on the HUD";
	return `${report.flags} flag${report.flags === 1 ? "" : "s"} at most${carried}`;
}

/** Prints one line for each map; true when every one is fine. */
export function reportIntel(log: string, maps: string[]): boolean {
	const reports = readIntel(log);
	let fine = true;
	for (const map of maps) {
		const found = reports.get(map);
		const problems = intelProblems(found);
		fine &&= problems.length === 0;
		console.log(problems.length > 0 || !found ? `FAIL  ${map}, intel icon: ${problems.join("; ")}` : `pass  ${map}, intel icon: ${intelSummary(found)}`);
	}
	return fine;
}
