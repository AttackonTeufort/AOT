// The host check's wave restart part (AOT_RestartWave, sm_aot_restart_wave).
// Reads the [HOSTCHECK] RESTART line of the check plugin
// (tests/aot_host_check/restart.inc): wave 2 was failed on purpose, and must
// come back as it was before it began. A map where wave 2 never began, or
// with a mission of one wave, has no line; the play says so itself. A payload
// map put back between its waves (host-check-putback.ts), a won wave on every
// map (host-check-won.ts) and the humans at the end of a wave's robots
// (host-check-required.ts) and at the start of a wave (host-check-freed.ts),
// and the points while no wave runs (host-check-locked.ts) are reported with it.

import { reportPutbacks } from "./host-check-putback";
import { reportFreed } from "./host-check-freed";
import { reportLocked } from "./host-check-locked";
import { reportSpared } from "./host-check-required";
import { reportWons } from "./host-check-won";

type Pair = readonly [before: number, after: number];
type Triple = readonly [before: number, during: number, after: number];

export type Restart = {
	again: number;
	by: string;
	called: number;
	cart: Pair;
	early: number;
	failed: number;
	flags: Pair;
	/** Money TF2 paid once the wave was back; 0 in logs from before it was noted. */
	late: number;
	money: Triple;
	points: Pair;
	speed: Triple;
	wave: Pair;
	won: number;
};

/** The carts' own drift (a lift, a swinging sign) in units that does not count as moved. */
const CART_NEAR = 64;

/** TF2's largest money pack: plr_yuno_rc1 pays $10 at each round start, a wave's own credits are far more. */
const LATE_PACK = 25;

/** Each map's report, by map. */
export function readRestarts(log: string): Map<string, Restart> {
	const found = new Map<string, Restart>();
	for (const match of log.matchAll(/\[HOSTCHECK\] RESTART map=(\S+) (.*)/g)) {
		const fields = new Map((match[2] as string).trim().split(/\s+/).map((field) => field.split("=") as [string, string]));
		const numbers = (name: string) => (fields.get(name) ?? "").split("/").map(Number);
		const one = (name: string) => numbers(name)[0] ?? Number.NaN;
		const pair = (name: string): Pair => [one(name), numbers(name)[1] ?? Number.NaN];
		const triple = (name: string): Triple => [one(name), numbers(name)[1] ?? Number.NaN, numbers(name)[2] ?? Number.NaN];
		found.set(match[1] as string, {
			again: one("again"),
			by: fields.get("by") ?? "",
			called: one("called"),
			cart: pair("cart"),
			early: one("early"),
			failed: one("failed"),
			flags: pair("flags"),
			late: fields.has("late") ? one("late") : 0,
			money: triple("money"),
			points: pair("points"),
			speed: triple("speed"),
			wave: pair("wave"),
			won: one("won"),
		});
	}
	return found;
}

/** What did not come back; empty when the wave restarted as it should. */
export function restartProblems(report: Restart | undefined, map = ""): string[] {
	if (report === undefined) return [];
	const problems: string[] = [];
	if (report.early !== 0) problems.push("AOT_RestartWave did not return false between waves");
	if (report.called === 0) problems.push("AOT_RestartWave returned false in a running wave");
	if (report.again !== 0) problems.push("a second AOT_RestartWave for the same wave did not return false");
	if (report.failed !== 1) problems.push(`mvm_wave_failed fired ${report.failed} times, not once`);
	if (report.won !== 0) problems.push("the restarted wave was counted as won");
	if (report.wave[1] !== report.wave[0]) problems.push(`wave ${report.wave[0]} came back as wave ${report.wave[1]}`);
	if (report.money[2] !== report.money[0]) problems.push(`the $${report.money[0]} from before the wave came back as $${report.money[2]}`);
	else if (!(report.late >= 0 && report.late <= LATE_PACK)) problems.push(`the $${report.money[0]} from before the wave came back, then changed by $${report.late}`);
	if (Math.abs(report.speed[2] - report.speed[0]) > 1) problems.push("the upgrades bought in the wave stayed");
	// A race map picks where its carts start anew each round (plr_hightower_event),
	// and cp_snowplow's train drives on its own: only a payload map's cart waits.
	if (report.cart[1] > CART_NEAR && map.startsWith("pl_")) problems.push(`the cart is ${report.cart[1]} units from where it was`);
	if (report.points[1] > 0) problems.push(`${report.points[1]} points kept their new owner`);
	if (report.flags[1] > 0) problems.push(`${report.flags[1]} intels are not where they were`);
	return problems;
}

/** One line for a map where the restart worked, or had nothing to restart. */
export function restartSummary(report: Restart | undefined): string {
	if (report === undefined) return "wave 2 did not begin in the play, so none was restarted";
	const moved = `cart ${report.cart[0]} units, ${report.points[0]} points, ${report.flags[0]} intels`;
	const late = report.late > 0 ? `; TF2 paid $${report.late} more after that` : "";
	return `the ${report.by} failed wave ${report.wave[0]} once and it came back with $${report.money[2]}, no upgrades and the map reset (moved before: ${moved})${late}`;
}

/** Prints each map's line; whether every restarted wave came back as it was. */
export function reportRestarts(log: string, maps: readonly string[]): boolean {
	const found = readRestarts(log);
	const spared = reportSpared(log);
	const won = reportWons(log);
	const freed = reportFreed(log);
	const locked = reportLocked(log);
	let fine = reportPutbacks(log) && spared && won && freed && locked;
	for (const map of maps) {
		const problems = restartProblems(found.get(map), map);
		fine &&= problems.length === 0;
		console.log(problems.length > 0 ? `FAIL  ${map}, wave restart: ${problems.join("; ")}` : `pass  ${map}, wave restart: ${restartSummary(found.get(map))}`);
	}
	return fine;
}
