// The host check's boss fight (github.com/AttackonTeufort/AOT/issues/13): a
// mission's boss comes on the robots' side as a giant with TF2's boss health
// bar and its mission's health, leaves its start, can be hurt and killed, and
// the wave goes on after it.
// Reads the [HOSTCHECK] BOSS line of the check plugin
// (tests/aot_host_check/boss.inc). It runs only with AOT_CHECK_BOSS set, and is
// read and reported with the Tank (host-check-tank.ts).

/** The server's arguments for it. */
export const BOSS_ARGS: readonly string[] = process.env.AOT_CHECK_BOSS ? ["-aot_host_check_boss"] : [];

export type Boss = {
	after: number;
	bar: boolean;
	came: boolean;
	died: boolean;
	giant: boolean;
	going: boolean;
	health: number;
	hit: number;
	moved: number;
	robotTeam: boolean;
};

/** The health the mission gives its boss: wave 6 of adv_peak_performance. */
const HEALTH = 35_000;
/** Units a boss moves in the watch at least. */
const MOVED = 100;

/** Each map's last report, by map. */
export function readBosses(log: string): Map<string, Boss> {
	const found = new Map<string, Boss>();
	const pattern = /\[HOSTCHECK\] BOSS map=(\S+) came=(\d) robot_team=(\d) giant=(\d) bar=(\d) health=(\d+) moved=(\d+) hit=(-?\d+) died=(\d) after=(\d+) going=(\d)/g;
	for (const match of log.matchAll(pattern)) {
		const [came, robotTeam, giant, bar, health, moved, hit, died, after, going] = match.slice(2).map(Number) as [number, number, number, number, number, number, number, number, number, number];
		found.set(match[1] as string, { after, bar: bar === 1, came: came === 1, died: died === 1, giant: giant === 1, going: going === 1, health, hit, moved, robotTeam: robotTeam === 1 });
	}
	return found;
}

/** What is wrong with the boss of a map; empty when it is fine. */
export function bossProblems(boss: Boss): string[] {
	if (!boss.came) return ["no boss came"];
	const problems: string[] = [];
	if (!boss.robotTeam) problems.push("the boss is on the humans' side");
	if (!boss.giant) problems.push("the boss is not a giant");
	if (!boss.bar) problems.push("the boss has no health bar");
	if (boss.health < HEALTH) problems.push(`the boss came with ${boss.health} of its mission's ${HEALTH} health`);
	if (boss.moved < MOVED) problems.push(`the boss moved ${boss.moved} units`);
	if (boss.hit <= 0) problems.push("a hit took no health from the boss");
	if (!boss.died) problems.push("the boss could not be killed");
	else if (boss.after === 0) problems.push("no robot came after the boss died");
	if (boss.came && !boss.going) problems.push("the wave ended during the boss fight");
	return problems;
}

/** Prints one line for each map that had a boss fight; true when every one is fine. */
export function reportBosses(log: string): boolean {
	let fine = true;
	for (const [map, boss] of readBosses(log)) {
		const problems = bossProblems(boss);
		fine &&= problems.length === 0;
		console.log(problems.length > 0 ? `FAIL  ${map}, boss: ${problems.join("; ")}` : `pass  ${map}, boss: ${boss.health} health, moved ${boss.moved}, died, and the wave went on`);
	}
	return fine;
}
