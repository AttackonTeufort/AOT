// The host check's look at BLU's spawn with the humans on BLU. Reads the
// [HOSTCHECK] FREED line of the check plugin (tests/aot_host_check/freed.inc):
// the spawn's gates are shut before every wave, and every BLU human can move
// once the wave begins, also one that TF2 left frozen.

export type Freed = ReadonlyMap<string, string>;

/** Each map's report, by map. */
export function readFreed(log: string): Map<string, Freed> {
	const found = new Map<string, Freed>();
	for (const match of log.matchAll(/\[HOSTCHECK\] FREED map=(\S+) (.*)/g)) {
		found.set(match[1] as string, new Map((match[2] as string).trim().split(/\s+/).map((field) => field.split("=") as [string, string])));
	}
	return found;
}

const pair = (report: Freed, name: string): [number, number] => {
	const [part = Number.NaN, all = Number.NaN] = (report.get(name) ?? "").split("/").map(Number);
	return [part, all];
};

export function freedProblems(report: Freed): string[] {
	const problems: string[] = [];
	if (report.get("attack") === "1") {
		for (const [name, when, waiting] of [
			["first", "before wave 1", 0],
			["won", "after a won wave", Number(report.get("waiting"))],
			["lost", "after a lost wave", 0],
		] as const) {
			const [shut, gates] = pair(report, name);
			if (shut + waiting < gates) problems.push(`${gates - shut - waiting} of BLU's ${gates} gate doors stood open ${when}`);
		}
	}
	const [opened, shutGates] = pair(report, "opened");
	if (opened === 0 && shutGates > 0) problems.push(`none of BLU's ${shutGates} shut gate doors opened as a wave began`);
	const [moving, living] = pair(report, "moving");
	if (moving < living) problems.push(`${living - moving} of ${living} BLU humans could not move as a wave began`);
	if (report.get("let") === "0") problems.push("a BLU human frozen as the wave began stayed frozen");
	return problems;
}

export function freedSummary(report: Freed): string {
	const gates = (["first", "won", "lost"] as const).map((name) => pair(report, name)).map(([shut, all]) => (all < 0 ? "not seen" : all === 0 ? "none" : `${shut} of ${all} shut`));
	const frozen = report.get("let") === "1" ? "; a frozen one was let go" : "";
	const [moving, living] = pair(report, "moving");
	const [opened, shutGates] = pair(report, "opened");
	const open = opened > 0 ? `, ${opened} of ${shutGates} opened as a wave began` : "";
	return `BLU's gate doors before wave 1: ${gates[0]}, after a won wave: ${gates[1]}, after a lost one: ${gates[2]}${open}; ${moving} of ${living} BLU humans could move${frozen}`;
}

/** Prints each map with humans on BLU; whether BLU's spawn held and let go as it should. */
export function reportFreed(log: string): boolean {
	let fine = true;
	for (const [map, report] of readFreed(log)) {
		const problems = freedProblems(report);
		fine &&= problems.length === 0;
		if (problems.length > 0) console.log(`FAIL  ${map}, BLU's spawn: ${problems.join("; ")}`);
		else if (report.get("attack") === "1") console.log(`pass  ${map}, BLU's spawn: ${freedSummary(report)}`);
	}
	return fine;
}
