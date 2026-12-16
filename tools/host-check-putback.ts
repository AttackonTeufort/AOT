// The host check's look at a payload map put back between waves. Reads the
// [HOSTCHECK] PUTBACK line of the check plugin
// (tests/aot_host_check/putback.inc): the cart, the points, the spawn rooms
// and the doors are as they were when wave 1 began, with no round restart,
// and in wave 2 the robots can take the points and open the doors again.

export type Putback = ReadonlyMap<string, string>;

/** A cart this close to its start is back. */
const CART_NEAR = 64;

/** Maps that keep the round restart: g_AotRestartMaps in putback_record.inc. */
const KEEPS_RESTART: ReadonlySet<string> = new Set(["pl_frontier_final"]);

/** Each map's report, by map. */
export function readPutbacks(log: string): Map<string, Putback> {
	const found = new Map<string, Putback>();
	for (const match of log.matchAll(/\[HOSTCHECK\] PUTBACK map=(\S+) (.*)/g)) {
		found.set(match[1] as string, new Map((match[2] as string).trim().split(/\s+/).map((field) => field.split("=") as [string, string])));
	}
	return found;
}

const pair = (report: Putback, name: string): [number, number] => {
	const [before, after] = (report.get(name) ?? "").split("/").map(Number);
	return [before ?? Number.NaN, after ?? Number.NaN];
};

export function putbackProblems(report: Putback, map = ""): string[] {
	const problems: string[] = [];
	const number = (name: string) => Number(report.get(name));
	const how = report.get("how");
	if (how === "restart" && KEEPS_RESTART.has(map)) return problems;
	if (how === "restart") problems.push("the round restarted in its place (the log says why)");
	else if (number("rounds") > 0) problems.push(`the round started ${number("rounds")} times between the waves`);
	if (!(Math.abs(number("after")) <= CART_NEAR)) problems.push(`the cart was ${number("after")} units from its start when wave 2 began`);
	for (const [name, what] of [["doors", "doors"], ["rooms", "spawn rooms"], ["points", "points"]] as const) {
		if (number(name) !== 0) problems.push(`${number(name)} ${what} were not as in wave 1`);
	}
	const [cart, cartAgain] = pair(report, "cart");
	const [captured, capturedAgain] = pair(report, "captured");
	const [gates, gatesAgain] = pair(report, "gates");
	if (cart > CART_NEAR && !(cartAgain > CART_NEAR)) problems.push("the robots did not push the cart in wave 2");
	// Both waves stop at the first point, so the same doors open.
	if (captured === 1 && capturedAgain === 1 && gates > 0 && gatesAgain === 0) problems.push(`the first point opened ${gates} doors in wave 1 and none in wave 2`);
	return problems;
}

export function putbackSummary(report: Putback, map = ""): string {
	if (report.get("how") === "restart" && KEEPS_RESTART.has(map)) return "this map keeps the round restart";
	const [captured, capturedAgain] = pair(report, "captured");
	const [gates, gatesAgain] = pair(report, "gates");
	const [cart, cartAgain] = pair(report, "cart");
	const did = report.get("how") === "put_back" ? `put back from ${report.get("at_win")} units with no round restart` : "nothing to put back";
	return `${did}; points taken ${captured} then ${capturedAgain}, doors opened ${gates} then ${gatesAgain}, cart pushed ${cart} then ${cartAgain} units`;
}

/** Prints each map that has a report; whether every one was put back. */
export function reportPutbacks(log: string): boolean {
	let fine = true;
	for (const [map, report] of readPutbacks(log)) {
		const problems = putbackProblems(report, map);
		fine &&= problems.length === 0;
		console.log(problems.length > 0 ? `FAIL  ${map}, put back: ${problems.join("; ")}` : `pass  ${map}, put back: ${putbackSummary(report, map)}`);
	}
	return fine;
}
