// The host check's Tank part (github.com/AttackonTeufort/AOT/issues/14): on a
// payload map a Tank starts where the cart is and keeps the share of its
// health that is the share of the track still ahead, never below a quarter
// (tank_start.inc); on every other map the mission loads without its Tanks
// (mission_tanks.inc), so the wave panel shows none and none comes.
// Reads the [HOSTCHECK] TANK line of the check plugin
// (tests/aot_host_check/tank.inc), which plays a mission's wave with a Tank on
// each map where the humans defend, with the cart put halfway along its track.
// It runs only with AOT_CHECK_TANKS set. Every Tank, BLU's too
// (host-check-walk.ts), is also measured next to the cart it stands in for
// (TANKSIZE, tests/aot_host_check/tank_size.inc, and AOT's aot_tank_size trace).

import { BOSS_ARGS, reportBosses } from "./host-check-boss";

/** The server's arguments for it, and for the boss fight (host-check-boss.ts). */
export const TANK_ARGS: readonly string[] = [...(process.env.AOT_CHECK_TANKS ? ["-aot_host_check_tanks"] : []), ...BOSS_ARGS];

export type Tank = {
	ahead: number;
	health: number;
	mission: number;
	moved: number;
	panel: number;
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
	const pattern = /\[HOSTCHECK\] TANK map=(\S+) payload=(\d) ahead=(-?\d+) health=(\d+) mission=(\d+) start=(\d+) moved=(\d+) skipped=(\d) there=(\d)(?: panel=(\d+))?/g;
	for (const match of log.matchAll(pattern)) {
		const [payload, ahead, health, mission, start, moved, skipped, there, panel] = match.slice(2).map((part) => Number(part ?? 0)) as [number, number, number, number, number, number, number, number, number];
		found.set(match[1] as string, { ahead, health, mission, moved, panel, payload: payload === 1, skipped: skipped === 1, start, there: there === 1 });
	}
	return found;
}

/** What is wrong with the Tank of a map; empty when it is fine. */
export function tankProblems(tank: Tank): string[] {
	if (!tank.payload) {
		const problems: string[] = [];
		if (tank.panel > 0) problems.push(`the wave panel shows ${tank.panel} Tank icon${tank.panel === 1 ? "" : "s"} on a map without a cart`);
		if (tank.skipped || tank.there) problems.push("a Tank came on a map without a cart");
		return problems;
	}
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
	if (!tank.payload) return "not in the mission, there is no cart";
	return `${tank.health} of ${tank.mission} health with ${tank.ahead}% of the track ahead, ${tank.start} units from the cart, moved ${tank.moved}`;
}

export type TankSize = { cart: number[]; now: number[]; parts: number[]; through: number; throughFull: number; nodes: number; when: string };

/** Units a Tank may be longer or wider than the cart: one scale fits both sides only roughly. */
const SIZE_SLACK = 40;

/** Every measured Tank, by map. */
export function readTankSizes(log: string): Map<string, TankSize[]> {
	const found = new Map<string, TankSize[]>();
	let cart: number[] = [];
	const pattern = /aot_tank_size .*? cart_long=(\d+) cart_wide=(\d+) cart_high=(\d+)|\[HOSTCHECK\] TANKSIZE map=(\S+) when=(\w+) scale=\S+ long=(\d+) wide=(\d+) high=(\d+) parts=(\d+)\/(\d+) nodes=(\d+) through=(\d+) through_full=(\d+)/g;
	for (const match of log.matchAll(pattern)) {
		if (match[4] === undefined) {
			cart = match.slice(1, 4).map(Number);
			continue;
		}
		const [long, wide, high, sized, parts, nodes, through, throughFull] = match.slice(6).map(Number) as [number, number, number, number, number, number, number, number];
		const size = { cart, nodes, now: [long, wide, high], parts: [sized, parts], through, throughFull, when: match[5] as string };
		found.set(match[4], [...(found.get(match[4]) ?? []), size]);
	}
	return found;
}

export function tankSizeProblems(size: TankSize): string[] {
	const problems: string[] = [];
	const [long = 0, wide = 0] = size.now;
	const [cartLong = 0, cartWide = 0] = size.cart;
	if (long > cartLong + SIZE_SLACK || wide > cartWide + SIZE_SLACK) problems.push(`it is ${long} by ${wide}, the cart ${cartLong} by ${cartWide}`);
	if (size.parts[0] !== size.parts[1]) problems.push(`${size.parts[0]} of its ${size.parts[1]} parts have its size`);
	if (size.through > size.throughFull) problems.push(`it is in a wall at ${size.through} of ${size.nodes} nodes, at TF2's size at ${size.throughFull}`);
	return problems;
}

/** Prints one line for each map that sent a Tank; true when every one is fine. */
export function reportTanks(log: string): boolean {
	let fine = true;
	for (const [map, sizes] of readTankSizes(log)) {
		for (const size of sizes) {
			const problems = tankSizeProblems(size);
			fine &&= problems.length === 0;
			console.log(
				problems.length > 0
					? `FAIL  ${map}, Tank size (${size.when}): ${problems.join("; ")}`
					: `pass  ${map}, Tank size (${size.when}): ${size.now.join(" x ")}, the cart ${size.cart.join(" x ")}; in a wall or ceiling at ${size.through} of ${size.nodes} nodes, ${size.throughFull} at TF2's size`
			);
		}
	}
	for (const [map, tank] of readTanks(log)) {
		const problems = tankProblems(tank);
		fine &&= problems.length === 0;
		console.log(problems.length > 0 ? `FAIL  ${map}, Tank: ${problems.join("; ")}` : `pass  ${map}, Tank: ${tankSummary(tank)}`);
	}
	return reportBosses(log) && fine;
}
