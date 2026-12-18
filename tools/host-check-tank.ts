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

import { join } from "node:path";

import type { AotFile } from "./aot-files";
import { BOSS_ARGS, reportBosses } from "./host-check-boss";
import { COMPILERS, compilePlugin } from "./sourcemod";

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

/** One aot_tank_scale trace: AOT scaled a Tank's health for the humans and the server (tank_scale.inc). */
export type TankScale = { base: number; damage: number; health: number; max: number; players: number; scale: number; server: number; why: string };

/** AOT_TANK_SCALE_MOST_HEALTH. */
const MOST_HEALTH = 100_000_000;

export function readTankScales(log: string): TankScale[] {
	const pattern = /aot_tank_scale why=(\w+) players=(\d+) server=([\d.]+) scale=([\d.]+) damage=([\d.]+) health=(-?\d+) max=(\d+) base=(\d+)/g;
	return [...log.matchAll(pattern)].map((match) => {
		const [players, server, scale, damage, health, max, base] = match.slice(2).map(Number) as [number, number, number, number, number, number, number];
		return { base, damage, health, max, players, scale, server, why: match[1] as string };
	});
}

/** What is wrong with one scaling; empty when its most health is its base times the scale. */
export function tankScaleProblems(scale: TankScale): string[] {
	const wanted = Math.min(Math.max(Math.round(scale.base * scale.scale), 1), MOST_HEALTH);
	const problems: string[] = [];
	if (Math.abs(scale.max - wanted) > 1) problems.push(`most health ${scale.max}, base ${scale.base} x${scale.scale} is ${wanted}`);
	if (scale.health > scale.max) problems.push(`health ${scale.health} over its most ${scale.max}`);
	return problems;
}

/** Every Tank that came was scaled at its spawn, again when the check made the server x1000, and again when a human joined. */
export function reportTankScales(log: string, tanksCame: number): boolean {
	const scales = readTankScales(log);
	let fine = true;
	for (const scale of scales) {
		const problems = tankScaleProblems(scale);
		fine &&= problems.length === 0;
		const what = `${scale.why}, ${scale.players} human${scale.players === 1 ? "" : "s"}, server x${scale.server}`;
		console.log(problems.length > 0 ? `FAIL  Tank scale (${what}): ${problems.join("; ")}` : `pass  Tank scale (${what}): x${scale.scale}, ${scale.health} of ${scale.max} health, base ${scale.base}, damage x${scale.damage}`);
	}
	const spawns = scales.filter((scale) => scale.why === "spawn").length;
	const changes = scales.filter((scale) => scale.why === "change" && scale.server === 11);
	const fewest = Math.min(...scales.filter((scale) => scale.why === "spawn").map((scale) => scale.players));
	const x1000 = changes.filter((scale) => scale.players === fewest).length;
	const joined = changes.filter((scale) => scale.players > fewest).length;
	if (tanksCame > 0 && (spawns < tanksCame || x1000 < tanksCame || joined < tanksCame)) {
		console.log(`FAIL  Tank scale: ${tanksCame} Tank${tanksCame === 1 ? "" : "s"} came, ${spawns} scaled at the spawn, ${x1000} again at x1000, ${joined} again when a human joined`);
		return false;
	}
	return fine;
}

/** The unit test of the formula (tests/aot_tank_scale_test.sp), built for the test server. */
export async function buildTankScaleTest(out: string): Promise<AotFile> {
	const smx = join(out, "aot_tank_scale_test.smx");
	await compilePlugin(COMPILERS[0], "tests/aot_tank_scale_test.sp", smx);
	return { from: smx, to: "addons/sourcemod/plugins/aot_tank_scale_test.smx" };
}

/** Its line: cases run and failed; null when it did not run. */
export function readTankScaleTest(log: string): { cases: number; failed: number } | null {
	const match = /\[UNITTEST\] tank_scale cases=(\d+) failed=(\d+)/.exec(log);
	return match ? { cases: Number(match[1]), failed: Number(match[2]) } : null;
}

function reportTankScaleTest(log: string): boolean {
	const result = readTankScaleTest(log);
	const fine = result !== null && result.cases > 0 && result.failed === 0;
	for (const line of log.match(/\[UNITTEST\] tank_scale FAIL [^\r\n]*/g) ?? []) console.log(`FAIL  ${line.slice("[UNITTEST] ".length)}`);
	console.log(result === null ? "FAIL  Tank scale unit test: it did not run" : `${fine ? "pass" : "FAIL"}  Tank scale unit test: ${result.cases - result.failed} of ${result.cases} cases pass`);
	return fine;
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
	const came = [...readTanks(log).values()].filter((tank) => tank.payload && tank.there).length;
	const scaled = reportTankScales(log, came);
	return [reportTankScaleTest(log), scaled, reportBosses(log), fine].every(Boolean);
}
