// The host check's switch of side while the map runs: RED defending to BLU
// attacking or back, at wave 2, keeping the wave, the money and the upgrades
// (tests/aot_host_check/side.inc, AOT's side_live.inc). It runs only with
// AOT_CHECK_SIDE set in the environment.

/** The server option that turns it on; the check plugin looks for it. */
export const SIDE_ARGS: readonly string[] = process.env.AOT_CHECK_SIDE ? ["-aot_host_check_side"] : [];

/** Seconds it adds to a map: the wait for the switch, the ready-up and the watch. */
export const sideSeconds = (maps: number): number => (SIDE_ARGS.length > 0 ? maps * 240 : 0);

export type Side = ReadonlyMap<string, string>;

const TEAMS: Record<string, string> = { "2": "RED", "3": "BLU" };

/** Each map's report, by map: the fields of its [HOSTCHECK] SIDESWITCH line. */
export function readSides(log: string): Map<string, Side> {
	const found = new Map<string, Side>();
	for (const match of log.matchAll(/\[HOSTCHECK\] SIDESWITCH map=(\S+) (.*)/g)) {
		found.set(match[1] as string, new Map((match[2] as string).trim().split(/\s+/).map((field) => field.split("=") as [string, string])));
	}
	return found;
}

export function sideProblems(side: Side): string[] {
	const problems: string[] = [];
	const number = (name: string) => Number(side.get(name));
	const pair = (name: string) => (side.get(name) ?? "").split("/");
	if (side.get("from") === side.get("to")) problems.push(`the humans stayed on ${TEAMS[side.get("to") ?? ""] ?? side.get("to")}`);
	if (number("took") < 0) problems.push("the round never restarted on the new side");
	if (number("moved") !== 1) problems.push("AOT did not move the stand-in to the new side");
	if (number("bought") <= 0) problems.push("the stand-in bought no upgrade before the switch");
	const [waveBefore, waveAfter] = pair("wave");
	if (waveBefore !== waveAfter) problems.push(`wave ${waveBefore} became wave ${waveAfter}`);
	const [moneyBefore, moneyAfter] = pair("money");
	if (moneyBefore !== moneyAfter) problems.push(`money $${moneyBefore} became $${moneyAfter}`);
	const [speedBefore, speedAfter] = pair("speed").map(Number);
	if (!(Math.abs((speedBefore ?? 0) - (speedAfter ?? -1)) < 0.5)) problems.push(`the upgraded speed ${speedBefore} became ${speedAfter}`);
	if (number("began") !== 1) problems.push("the next wave never began");
	const robots = number("robots");
	if (robots <= 0) problems.push("no robot spawned in the next wave");
	if (number("robot_team") !== robots) problems.push(`${robots - number("robot_team")} of ${robots} robots on the humans' team`);
	if (number("own_room") !== robots) problems.push(`${robots - number("own_room")} of ${robots} robots spawned nearer the humans' spawn room`);
	return problems;
}

/** Prints each map that ran it; whether every switch kept the game and moved the robots. */
export function reportSides(log: string): boolean {
	const sides = readSides(log);
	let fine = SIDE_ARGS.length === 0 || sides.size > 0;
	if (!fine) console.log("FAIL  side switch: no map reported one");
	for (const [map, side] of sides) {
		const problems = sideProblems(side);
		fine &&= problems.length === 0;
		const to = TEAMS[side.get("to") ?? ""] ?? side.get("to");
		const good = `humans to ${to} in ${side.get("took")} s at wave ${side.get("wave")?.split("/")[1]}, money $${side.get("money")?.split("/")[1]} and upgrades kept; ${side.get("robots")} robots spawned in their own base`;
		console.log(problems.length > 0 ? `FAIL  ${map}, side switch: ${problems.join("; ")}` : `pass  ${map}, side switch: ${good}`);
	}
	return fine;
}
