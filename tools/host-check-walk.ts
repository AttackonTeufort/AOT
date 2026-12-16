// The host check's walk through a mission with the humans attacking as BLU:
// what the map itself gives each wave (tests/aot_host_check/walk.inc). Its
// round timer has to be BLU's clock, its respawn times BLU's, each wave the
// next of its stages, and a Tank BLU's, with RED's robots shooting at it.
// Runs with the two other ends of a wave (host-check-ends.ts).

type Fields = ReadonlyMap<string, string>;

/** Maps with no round timer of their own get AOT's. */
const AOT_TIMER = "aot_attack_timer";
/** A human may have to wait for the second respawn wave, and TF2 looks once a second. */
const RESPAWN_SLACK = 6;
/** Units between a spawned player and the map's nearest spawn point in use. */
const SPAWN_NEAR = 700;
/** Units between the cart and the start of the stage's track. */
const CART_NEAR = 250;

export type Walk = { done: Fields | undefined; ends: Fields[]; respawns: Fields[]; tanks: Fields[]; waves: Fields[] };

function fields(text: string): Fields {
	return new Map(
		text
			.trim()
			.split(/\s+/)
			.map((field) => {
				const at = field.indexOf("=");
				return [field.slice(0, at), field.slice(at + 1)] as [string, string];
			})
	);
}

/** Each map's walk, by map. */
export function readWalks(log: string): Map<string, Walk> {
	const found = new Map<string, Walk>();
	for (const match of log.matchAll(/\[HOSTCHECK\] WALK(WAVE|RESPAWN|END|TANK|DONE) (map=(\S+) .*)/g)) {
		const map = match[3] as string;
		const walk = found.get(map) ?? { done: undefined, ends: [], respawns: [], tanks: [], waves: [] };
		const line = fields(match[2] as string);
		if (match[1] === "WAVE") walk.waves.push(line);
		else if (match[1] === "RESPAWN") walk.respawns.push(line);
		else if (match[1] === "END") walk.ends.push(line);
		else if (match[1] === "TANK") walk.tanks.push(line);
		else walk.done = line;
		found.set(map, walk);
	}
	return found;
}

const number = (line: Fields | undefined, name: string) => Number(line?.get(name));

function stageProblems(walk: Walk): string[] {
	const stages = number(walk.done, "stages");
	if (!(stages > 1)) return [];
	const problems: string[] = [];
	const byStage = new Map<number, string>();
	for (const wave of walk.waves) {
		const stage = (number(wave, "wave") - 1) % stages;
		const points = wave.get("points") ?? "";
		const known = byStage.get(stage);
		if (known !== undefined && known !== points) problems.push(`wave ${wave.get("wave")} had points ${points}, not stage ${stage + 1}'s ${known}`);
		if (known === undefined && [...byStage.values()].includes(points)) problems.push(`wave ${wave.get("wave")} played points ${points} again, not stage ${stage + 1}`);
		byStage.set(stage, known ?? points);
	}
	return problems;
}

export function walkProblems(walk: Walk): string[] {
	const problems: string[] = [];
	if (walk.done === undefined || number(walk.done, "waves") < number(walk.done, "of")) problems.push(`${walk.done?.get("waves") ?? "no"} of ${walk.done?.get("of") ?? "the"} waves were won`);
	for (const wave of walk.waves) {
		const at = `wave ${wave.get("wave")}`;
		const timer = wave.get("timer");
		const total = number(wave, "total");
		const left = number(wave, "left");
		if (timer === "none") problems.push(`${at} showed no timer`);
		else if (timer !== "koth" && !(left > 0 && left >= total - 15 && left <= total)) problems.push(`${at}: ${timer} had ${left} of ${total} s after 10 s`);
		// The check kills the robots of a wave with a Tank until the Tank comes.
		if (number(wave, "robots") < 1 && !walk.tanks.some((tank) => tank.get("wave") === wave.get("wave"))) problems.push(`${at} had no robots in its first 10 s`);
		if (number(wave, "far") > 0) problems.push(`${at}: ${wave.get("far")} of ${wave.get("robots")} robots spawned away from RED's spawn`);
		if (number(wave, "blu") > SPAWN_NEAR) problems.push(`${at}: BLU spawned ${wave.get("blu")} units from its spawn`);
		if (number(wave, "cart") > CART_NEAR) problems.push(`${at}: the cart was ${wave.get("cart")} units from the start of its track`);
	}
	for (const respawn of walk.respawns) {
		const wave = walk.waves.find((line) => line.get("wave") === respawn.get("wave"));
		const most = 2 * Math.max(0, Number(wave?.get("respawn")?.split("/")[0])) + RESPAWN_SLACK;
		const seconds = number(respawn, "seconds");
		if (seconds < 0 || (Number.isFinite(most) && most > RESPAWN_SLACK && seconds > most)) problems.push(`wave ${respawn.get("wave")}: a dead human waited ${seconds} s (the map: ${wave?.get("respawn")})`);
	}
	for (const end of walk.ends) {
		const expected = end.get("by") === "expired" ? "lost" : "won";
		if (end.get("end") !== expected) problems.push(`wave ${end.get("wave")} (${end.get("by")}) was ${end.get("end")} after ${end.get("seconds")} s, not ${expected}`);
	}
	for (const tank of walk.tanks) {
		const at = `wave ${tank.get("wave")}'s Tank`;
		if (tank.get("team") !== "3") problems.push(`${at} was on team ${tank.get("team")}, not BLU`);
		if (!(number(tank, "robots_hit") > 0)) problems.push(`no robot hurt ${at}`);
		if (number(tank, "start") > 2000) problems.push(`${at} came ${tank.get("start")} units from the cart`);
	}
	return [...problems, ...stageProblems(walk)];
}

export function walkSummary(walk: Walk): string {
	const first = walk.waves[0];
	const timer = first?.get("timer") === AOT_TIMER ? "AOT's timer (the map has none)" : first?.get("timer") === "koth" ? "the hill's two clocks" : `the map's ${first?.get("timer")}`;
	const added = walk.ends.reduce((sum, end) => sum + number(end, "added"), 0);
	const stages = number(walk.done, "stages");
	const parts = [`${walk.done?.get("waves")} waves on ${timer}, ${first?.get("total")} s${added > 0 ? ` (+${added} s from the map)` : ""}`];
	if (stages > 1) parts.push(`${stages} stages, points ${walk.waves.map((wave) => wave.get("points")).join(" | ")}`);
	parts.push(`respawn ${walk.respawns.map((line) => `${line.get("seconds")} s`).join(", ")}`);
	for (const tank of walk.tanks) parts.push(`BLU's Tank: ${tank.get("hitters")} robots took ${number(tank, "health") - number(tank, "left")} of its ${tank.get("health")} health`);
	return parts.join("; ");
}

/** Prints each map that was walked; whether every one gave BLU what it has. */
export function reportWalks(log: string): boolean {
	let fine = true;
	for (const [map, walk] of readWalks(log)) {
		const problems = walkProblems(walk);
		fine &&= problems.length === 0;
		console.log(problems.length > 0 ? `FAIL  ${map}, waves as BLU: ${problems.join("; ")}` : `pass  ${map}, waves as BLU: ${walkSummary(walk)}`);
	}
	return fine;
}
