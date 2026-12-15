// The host check's robot Engineer part: reads the nests AOT made on each map
// and what the robot Engineers built on them ([HOSTCHECK] NESTS lines of the
// check plugin, tests/aot_host_check/nests.inc). A normal map needs nests,
// each with its sentry and teleporter hints, none of them in a spawn room;
// a robot Engineer that came in the watch must have put a sentry up.

export type Nests = {
	engineers: number;
	inSpawn: number;
	nearBlu: number;
	nearRed: number;
	nests: number;
	paired: number;
	sentries: number;
	teleporters: number;
};

/** Each map's last report, by map. */
export function readNests(log: string): Map<string, Nests> {
	const found = new Map<string, Nests>();
	const pattern =
		/\[HOSTCHECK\] NESTS map=(\S+) nests=(\d+) paired=(\d+) in_spawn=(\d+) near_red=(\d+) near_blu=(\d+) engineers=(\d+) sentries=(\d+) teleporters=(\d+)/g;
	for (const match of log.matchAll(pattern)) {
		const [nests, paired, inSpawn, nearRed, nearBlu, engineers, sentries, teleporters] = match.slice(2).map(Number);
		found.set(match[1] as string, {
			engineers: engineers ?? 0,
			inSpawn: inSpawn ?? 0,
			nearBlu: nearBlu ?? 0,
			nearRed: nearRed ?? 0,
			nests: nests ?? 0,
			paired: paired ?? 0,
			sentries: sentries ?? 0,
			teleporters: teleporters ?? 0,
		});
	}
	return found;
}

/** What is wrong with a map's nests; empty when they are fine. mvm_ maps keep their own nests. */
export function nestProblems(map: string, nests: Nests | undefined): string[] {
	if (nests === undefined) return ["no report on the robot Engineers' nests"];
	const problems: string[] = [];
	if (nests.nests === 0 && !map.toLowerCase().startsWith("mvm_")) problems.push("AOT made no nest");
	if (nests.paired < nests.nests) problems.push(`${nests.nests - nests.paired} of ${nests.nests} nests lack a sentry or teleporter hint`);
	if (nests.inSpawn > 0) problems.push(`${nests.inSpawn} nest hints stand in a spawn room`);
	if (nests.engineers > 0 && nests.sentries === 0) problems.push(`${nests.engineers} robot Engineers came and built no sentry`);
	return problems;
}

/** One line for a map whose nests are fine. */
export function nestSummary(nests: Nests): string {
	const built =
		nests.engineers > 0
			? `${nests.engineers} robot Engineers built up to ${nests.sentries} sentries and ${nests.teleporters} teleporters`
			: "no robot Engineer came in the watch";
	return `${nests.nests} nests, none in a spawn room (closest ${nests.nearRed} units from a RED spawn, ${nests.nearBlu} from a BLU one), ${built}`;
}
