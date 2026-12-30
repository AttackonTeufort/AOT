// The host check's look at a won wave. Reads the [HOSTCHECK] WON line of the
// check plugin (tests/aot_host_check/won.inc): between the win of wave 1 and
// the start of wave 2 no round starts, no player is respawned, no building is
// lost and the map is as it was when wave 1 began; and in wave 2 the
// objective can be taken again. And from the PLAY line (attack.inc): BLU's
// humans have an objective to take on every cp_ and plr_ map.

import { readEnds } from "./host-check-ends";
import { readSpared } from "./host-check-required";

export type Won = ReadonlyMap<string, string>;

/** Maps that keep the round restart: g_AotRestartMaps in putback_record.inc. */
const KEEPS_RESTART: ReadonlySet<string> = new Set(["pl_frontier_final"]);

/** Each map's report, by map. */
export function readWons(log: string): Map<string, Won> {
	const found = new Map<string, Won>();
	for (const match of log.matchAll(/\[HOSTCHECK\] WON map=(\S+) (.*)/g)) {
		found.set(match[1] as string, new Map((match[2] as string).trim().split(/\s+/).map((field) => field.split("=") as [string, string])));
	}
	return found;
}

/** Why this map may restart its round after a won wave; empty when it may not. */
export function mayRestart(report: Won, map: string): string {
	if (KEEPS_RESTART.has(map)) return "this map keeps the round restart";
	return report.get("stage") === "1" ? "the next wave is on another stage" : "";
}

export function wonProblems(report: Won, map = ""): string[] {
	const problems: string[] = [];
	const number = (name: string) => Number(report.get(name));
	if (number("wave2") !== 1) return ["wave 2 did not begin after wave 1 was won"];
	if (mayRestart(report, map) === "") {
		if (report.get("finish") === "restart") problems.push("AOT restarted the round to end the wave (the log says why)");
		if (report.get("how") === "restart") problems.push("AOT restarted the round to put the map back (the log says why)");
		if (number("rounds") !== 0) problems.push(`the round started ${number("rounds")} times between the waves`);
		if (number("respawns") !== 0) problems.push("a living player was respawned");
		if (number("building") !== 1) problems.push("a building was lost");
	}
	// Another stage has other doors, rooms and points.
	if (report.get("stage") !== "1") for (const [name, what] of [["doors", "doors"], ["rooms", "spawn rooms"], ["points", "points"]] as const) {
		if (number(name) !== 0) problems.push(`${number(name)} ${what} were not as in wave 1`);
	}
	if (number("again") === 0) problems.push("the objective could not be played again in wave 2");
	return problems;
}

export function wonSummary(report: Won, map = ""): string {
	const by = report.get("by") === "objective" ? `its objective (${report.get("did")})` : report.get("finish") === "robots" ? "killing the robots" : "the clock";
	const next = report.get("again") === "1" ? "played again in wave 2" : "wave 2 began";
	const restart = mayRestart(report, map);
	const how = restart === "" ? "no round restart, no respawn, buildings kept" : `the round may restart: ${restart}`;
	return `won by ${by}; ${how}; ${next}`;
}

/**
 * The cp_ and plr_ maps where BLU's humans attacked and the check found nothing for
 * them to take. Killing the robots still won wave 1, which hid cp_cloak's
 * missing objective until a wave had more robots than its clock allows, and
 * that of every cart race (#108).
 *
 * Wave 1 can also end before the stand-in turns to the objective: no support
 * robot was left when the last robot it needs died (SPARED watch=0). The
 * check of the last wave (ENDS) then has to show that there is an objective.
 */
export function withoutObjective(log: string): string[] {
	const spared = readSpared(log);
	const ends = readEnds(log);
	const takenLater = (map: string): boolean => {
		const step = spared.get(map);
		const last = ends.get(map);
		const endedFirst = step?.get("support") === "1" && step.get("seen") === "1" && step.get("watch") === "0";
		return endedFirst && last?.get("last_won") === "1" && (last.get("did") ?? "none") !== "none";
	};
	return [...log.matchAll(/\[HOSTCHECK\] PLAY map=((?:cp|plr)_\S+) .*\battack=1 did=none /g)].map((match) => match[1] as string).filter((map) => !takenLater(map));
}

/** Prints each map that has a report; whether every won wave went on as it should. */
export function reportWons(log: string): boolean {
	const without = withoutObjective(log);
	for (const map of without) console.log(`FAIL  ${map}, won wave: BLU's humans had no objective to take`);
	let fine = without.length === 0;
	for (const [map, report] of readWons(log)) {
		const problems = wonProblems(report, map);
		fine &&= problems.length === 0;
		console.log(problems.length > 0 ? `FAIL  ${map}, won wave: ${problems.join("; ")}` : `pass  ${map}, won wave: ${wonSummary(report, map)}`);
	}
	return fine;
}
