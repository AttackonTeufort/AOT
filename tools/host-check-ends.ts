// The host check's two other ends of a wave with the humans attacking as BLU:
// the clock that runs out, and the last wave's win, which wins the mission
// (tests/aot_host_check/ends.inc). It runs only with AOT_CHECK_ENDS set in
// the environment, for it takes many minutes a map. The walk through the
// mission's waves (host-check-walk.ts) runs after it.

import { reportParts } from "./host-check-parts";
import { reportSounds } from "./host-check-sounds";
import { reportWalks } from "./host-check-walk";

/** The server option that turns it on; the check plugin looks for it. */
export const ENDS_ARGS: readonly string[] = process.env.AOT_CHECK_ENDS ? ["-aot_host_check_ends"] : [];

/** Seconds it adds to a map: a few waves, each with the time the map gives BLU. */
export const endsSeconds = (maps: number): number => (ENDS_ARGS.length > 0 ? maps * 1800 : 0);

/** Seconds the loss may be off the clock: AOT looks every half second, TF2 ends the round after that. */
const CLOCK_NEAR = 3;

export type Ends = ReadonlyMap<string, string>;

/** Each map's report, by map: the fields of its [HOSTCHECK] ENDS line. */
export function readEnds(log: string): Map<string, Ends> {
	const found = new Map<string, Ends>();
	for (const match of log.matchAll(/\[HOSTCHECK\] ENDS map=(\S+) (.*)/g)) {
		found.set(match[1] as string, new Map((match[2] as string).trim().split(/\s+/).map((field) => field.split("=") as [string, string])));
	}
	return found;
}

export function endsProblems(ends: Ends): string[] {
	const problems: string[] = [];
	const number = (name: string) => Number(ends.get(name));
	const [before, after] = (ends.get("clock_wave") ?? "").split("/");
	if (!(Math.abs(number("clock_ran") - number("clock_set")) <= CLOCK_NEAR)) problems.push(`a wave with ${number("clock_set")} s on the clock was lost after ${number("clock_ran")} s`);
	if (number("clock_failed") !== 1 || number("clock_won") !== 0) problems.push(`out of time: ${number("clock_failed")} lost and ${number("clock_won")} won waves, not 1 and 0`);
	if (before !== after) problems.push(`out of time: wave ${before} came back as wave ${after}`);
	if (number("last_won") !== 1 || number("last_lost") !== 0) problems.push(`the last wave (${number("last")}): ${number("last_won")} won and ${number("last_lost")} lost, not 1 and 0`);
	if (number("mission") !== 1) problems.push(`mvm_mission_complete fired ${number("mission")} times, not once`);
	if (number("next") !== 0) problems.push(`after the last wave AOT went on to wave ${number("next")}`);
	return problems;
}

/** Prints each map that ran it; whether every one ended its waves right. */
export function reportEnds(log: string): boolean {
	let fine = [reportParts(log), reportSounds(log), reportWalks(log)].every(Boolean);
	for (const [map, ends] of readEnds(log)) {
		const problems = endsProblems(ends);
		fine &&= problems.length === 0;
		const good = `out of time after ${ends.get("clock_ran")} s, wave ${ends.get("clock_wave")?.split("/")[1]} again; the last wave (${ends.get("last")}, ${ends.get("did")}) won the mission`;
		console.log(problems.length > 0 ? `FAIL  ${map}, wave ends: ${problems.join("; ")}` : `pass  ${map}, wave ends: ${good}`);
	}
	return fine;
}
