// The host check's Tank part (github.com/AttackonTeufort/AOT/issues/14): on a
// payload map a Tank starts where the cart is and keeps the share of its
// health that is the share of the track still ahead, never below a quarter
// (tank_start.inc); on every other map AOT leaves it out (tank_live.inc).
// Reads the [HOSTCHECK] TANK line of the check plugin
// (tests/aot_host_check/tank.inc), which plays a mission's wave with a Tank on
// each map where the humans defend, with the cart put halfway along its track.
// It runs only with AOT_CHECK_TANKS set.

/** The server's arguments for it. */
export const TANK_ARGS: readonly string[] = process.env.AOT_CHECK_TANKS ? ["-aot_host_check_tanks"] : [];

export type Tank = {
	ahead: number;
	health: number;
	mission: number;
	moved: number;
	payload: boolean;
	skipped: boolean;
	start: number;
	there: boolean;
};

/** The least share of its mission health a Tank keeps: AOT_TANK_MIN_HEALTH_SHARE. */
const LEAST = 0.25;
/** How far the health's share may be from the track's: the route also has the bends AOT adds. */
const SHARE_SLACK = 0.1;
/** Units from the cart a Tank may start: the cart counts as on the route within 256 of a node, and it stands above it. */
const START_SLACK = 400;

/** Each map's last report, by map. */
export function readTanks(log: string): Map<string, Tank> {
	const found = new Map<string, Tank>();
	const pattern = /\[HOSTCHECK\] TANK map=(\S+) payload=(\d) ahead=(-?\d+) health=(\d+) mission=(\d+) start=(\d+) moved=(\d+) skipped=(\d) there=(\d)/g;
	for (const match of log.matchAll(pattern)) {
		const [payload, ahead, health, mission, start, moved, skipped, there] = match.slice(2).map(Number) as [number, number, number, number, number, number, number, number];
		found.set(match[1] as string, { ahead, health, mission, moved, payload: payload === 1, skipped: skipped === 1, start, there: there === 1 });
	}
	return found;
}

/** What is wrong with the Tank of a map; empty when it is fine. */
export function tankProblems(tank: Tank): string[] {
	if (!tank.payload) return tank.skipped && !tank.there ? [] : ["a Tank came on a map without a cart"];
	if (tank.skipped || !tank.there) return ["no Tank came on a payload map"];
	const problems: string[] = [];
	const wanted = Math.max(tank.ahead / 100, LEAST);
	if (tank.mission === 0 || Math.abs(tank.health / tank.mission - wanted) > SHARE_SLACK) {
		problems.push(`the Tank has ${tank.health} of its mission's ${tank.mission} health with ${tank.ahead}% of the track ahead`);
	}
	if (tank.start > START_SLACK) problems.push(`the Tank started ${tank.start} units from the cart`);
	if (tank.moved === 0) problems.push("the Tank did not move");
	return problems;
}

/** One line for a map whose Tank is fine. */
export function tankSummary(tank: Tank): string {
	if (!tank.payload) return "left out, there is no cart";
	return `${tank.health} of ${tank.mission} health with ${tank.ahead}% of the track ahead, ${tank.start} units from the cart, moved ${tank.moved}`;
}

/** Prints one line for each map that sent a Tank; true when every one is fine. */
export function reportTanks(log: string): boolean {
	let fine = true;
	for (const [map, tank] of readTanks(log)) {
		const problems = tankProblems(tank);
		fine &&= problems.length === 0;
		console.log(problems.length > 0 ? `FAIL  ${map}, Tank: ${problems.join("; ")}` : `pass  ${map}, Tank: ${tankSummary(tank)}`);
	}
	return fine;
}
