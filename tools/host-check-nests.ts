// The host check's robot Engineer part: reads the nests AOT made on each map
// and what the robot Engineers built on them ([HOSTCHECK] NESTS lines of the
// check plugin, tests/aot_host_check/nests.inc). A normal map needs nests,
// each with its sentry and teleporter hints, none of them in a spawn room, and
// with room for the Engineer that arrives there (#155);
// a robot Engineer that came in the watch must have put a sentry up. A mesh of
// a few areas is one open field with nowhere to build (vsh_skirmish has one area).

const SMALL_MESH = 10;

export type Nests = {
	areas: number;
	engineers: number;
	inSpawn: number;
	nearBlu: number;
	nearRed: number;
	nests: number;
	noRoom: number;
	paired: number;
	sentries: number;
	teleporters: number;
};

/** Each map's last report, by map. */
export function readNests(log: string): Map<string, Nests> {
	const found = new Map<string, Nests>();
	const pattern =
		/\[HOSTCHECK\] NESTS map=(\S+) nests=(\d+) paired=(\d+) in_spawn=(\d+) near_red=(\d+) near_blu=(\d+) engineers=(\d+) sentries=(\d+) teleporters=(\d+)(?: areas=(\d+))?(?: no_room=(\d+))?/g;
	for (const match of log.matchAll(pattern)) {
		const [nests, paired, inSpawn, nearRed, nearBlu, engineers, sentries, teleporters, areas, noRoom] = match.slice(2).map((field) => Number(field ?? 0));
		found.set(match[1] as string, {
			areas: areas ?? 0,
			engineers: engineers ?? 0,
			inSpawn: inSpawn ?? 0,
			nearBlu: nearBlu ?? 0,
			nearRed: nearRed ?? 0,
			nests: nests ?? 0,
			noRoom: noRoom ?? 0,
			paired: paired ?? 0,
			sentries: sentries ?? 0,
			teleporters: teleporters ?? 0,
		});
	}
	return found;
}

/** The map's mesh is too small for a nest. */
const isSmall = (nests: Nests) => nests.nests === 0 && nests.areas > 0 && nests.areas < SMALL_MESH;

const isMvmMap = (map: string) => map.toLowerCase().startsWith("mvm_");

/** What is wrong with a map's nests; empty when they are fine. mvm_ maps keep their own nests. */
export function nestProblems(map: string, nests: Nests | undefined): string[] {
	if (nests === undefined) return ["no report on the robot Engineers' nests"];
	const problems: string[] = [];
	if (nests.nests === 0 && !isSmall(nests) && !isMvmMap(map)) problems.push("AOT made no nest");
	if (nests.paired < nests.nests) problems.push(`${nests.nests - nests.paired} of ${nests.nests} nests lack a sentry or teleporter hint`);
	if (nests.inSpawn > 0) problems.push(`${nests.inSpawn} nest hints stand in a spawn room`);
	if (nests.noRoom > 0 && !isMvmMap(map)) problems.push(`${nests.noRoom} of ${nests.nests} nests have no room for an Engineer`);
	if (nests.engineers > 0 && nests.sentries === 0) problems.push(`${nests.engineers} robot Engineers came and built no sentry`);
	return problems;
}

/** Fewer places than this for a stage, on a map whose other stages have more, means they were picked wrongly. */
const FEW_PLACES = 3;

/**
 * AOT picks the places again for each stage of a map (aot/engineer_nests.inc): what is wrong with a stage that got too few.
 * A load that AOT leaves to switch the humans' side does not count: nobody plays on it (#213).
 */
export function stageNestProblems(map: string, log: string): string[] {
	const counts: number[] = [];
	let leaving = false;
	for (const [line, count, place] of log.matchAll(/AOT: (\d+) places for robot Engineers to build on (\S+)|AOT: \S+ loads again with the humans on |-------- Mapchange to /g)) {
		if (count === undefined) leaving = line.startsWith("AOT:");
		else if (place === map && !leaving) counts.push(Number(count));
	}
	const most = Math.max(0, ...counts);
	const few = counts.filter((count) => count < FEW_PLACES).length;
	return few > 0 && most >= FEW_PLACES ? [`${few} of ${counts.length} times AOT picked places it found fewer than ${FEW_PLACES}, and ${most} at best`] : [];
}

/** One line for a map whose nests are fine. */
export function nestSummary(nests: Nests): string {
	if (isSmall(nests)) return `none, the map's navigation mesh has only ${nests.areas} areas`;
	const built =
		nests.engineers > 0
			? `${nests.engineers} robot Engineers built up to ${nests.sentries} sentries and ${nests.teleporters} teleporters`
			: "no robot Engineer came in the watch";
	return `${nests.nests} nests, none in a spawn room (closest ${nests.nearRed} units from a RED spawn, ${nests.nearBlu} from a BLU one), ${built}`;
}
