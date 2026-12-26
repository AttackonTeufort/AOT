// The host check's navigation mesh part: while AOT makes a map's mesh
// (nav.inc) sv_cheats is on, so AOT refuses every connection until the map has
// loaded again, and lets players in after (github.com/AttackonTeufort/AOT/issues/86).
// Reads the check plugin's [HOSTCHECK] NAV and NAVJOIN lines
// (tests/aot_host_check/nav_join.inc), which ask AOT's OnClientConnect as
// SourceMod does for a connection, once when the build starts and once after.

/** What a player sees when AOT refuses it during a build. */
export const NAV_REFUSED = "Server is preparing this map, try again in a few minutes";

export type NavJoin = { allowed: number; cheats: number; message: string };
export type NavBuild = { after?: NavJoin; during?: NavJoin; seconds?: number };

/** Each map's mesh build, by map: how long it took, and the join asked during and after it. */
export function readNavBuilds(log: string): Map<string, NavBuild> {
	const found = new Map<string, NavBuild>();
	const build = (map: string) => found.get(map) ?? (found.set(map, {}).get(map) as NavBuild);
	for (const match of log.matchAll(/\[HOSTCHECK\] NAV map=(\S+) seconds=(\d+)/g)) build(match[1] as string).seconds = Number(match[2]);
	for (const match of log.matchAll(/\[HOSTCHECK\] NAVJOIN map=(\S+) building=(\d) allowed=(-?\d) cheats=(-?\d+) msg=([^\r\n]*)/g)) {
		const join = { allowed: Number(match[3]), cheats: Number(match[4]), message: (match[5] as string).trim() };
		if (match[2] === "1") build(match[1] as string).during = join;
		else build(match[1] as string).after = join;
	}
	return found;
}

/** What is wrong with a map's build; empty when players were kept out during it and let in after. */
export function navBuildProblems(build: NavBuild): string[] {
	const problems: string[] = [];
	const { during, after } = build;
	if (during === undefined) problems.push("no join was asked while the mesh was made");
	else if (during.allowed === -1) problems.push("AOT's OnClientConnect could not be asked during the build");
	else if (during.allowed !== 0) problems.push(`a player could join during the build, with sv_cheats ${during.cheats}`);
	else if (during.message !== NAV_REFUSED) problems.push(`the refused player saw "${during.message}"`);
	// A build that has not finished has no after.
	if (build.seconds === undefined) return problems;
	if (after === undefined) problems.push("no join was asked after the map loaded again");
	else if (after.allowed !== 1) problems.push("players were still refused after the map loaded again");
	else if (after.cheats !== 0) problems.push(`sv_cheats was ${after.cheats} when players could join again`);
	return problems;
}

/** How often and how long TF2 worked out a map's nav mesh again, and how much of it AOT spread over frames (nav_lookouts.inc). */
export type NavWork = { areas: number; done: number; longest: number; map: string; started: number; times: number };

/** The [HOSTCHECK] NAVWORK lines, one for each map. */
export function readNavWork(log: string): NavWork[] {
	return [...log.matchAll(/\[HOSTCHECK\] NAVWORK map=(\S+) times=(-?\d+) longest=([\d.]+) started=(\d+) done=(\d+) areas=(\d+)/g)].map(([, map, times, longest, started, done, areas]) => ({
		areas: Number(areas),
		done: Number(done),
		longest: Number(longest),
		map: map as string,
		started: Number(started),
		times: Number(times),
	}));
}

/** What is wrong with it, or undefined. The time itself is only told: these machines are not equally fast. */
export function navWorkProblem(work: NavWork): string | undefined {
	return work.started > 0 && work.done === 0 ? `AOT took over TF2's nav work ${work.started} times and never finished it` : undefined;
}

/** Prints one line for each mesh AOT made and each map's nav work; true when players were kept out of every build and no work was left. */
export function reportNavBuilds(log: string): boolean {
	let fine = true;
	for (const [map, build] of readNavBuilds(log)) {
		const problems = navBuildProblems(build);
		fine &&= problems.length === 0;
		const took = build.seconds === undefined ? "AOT started its navigation mesh" : `AOT made its navigation mesh in ${build.seconds} s`;
		console.log(problems.length > 0 ? `FAIL  ${map}, nav mesh build: ${problems.join("; ")}` : `nav   ${map}: ${took}, joins refused meanwhile ("${NAV_REFUSED}"), open again with sv_cheats 0`);
	}
	for (const work of readNavWork(log)) {
		const problem = navWorkProblem(work);
		fine &&= problem === undefined;
		const told = work.times < 0 ? "TF2's nav work was not found, so not timed" : `TF2 worked out the nav mesh ${work.times} times, the longest took ${work.longest} ms; AOT spread ${work.done} of them over frames (${work.areas} areas)`;
		console.log(problem === undefined ? `nav   ${work.map}: ${told}` : `FAIL  ${work.map}, nav work: ${problem}`);
	}
	return fine;
}
