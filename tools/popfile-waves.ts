// What a wave of a population file sends, counted the way the site and the
// mission reader both show it: the robots that must die, and Tanks and bosses
// apart. Used by tools/mission-survey.ts and site/scripts/missions.ts.

import { block, blocks, get, getAll, type Kv, lower, str } from "./popfile-kv";

/** How deep a robot's Template may point at another template. */
const TEMPLATE_DEPTH = 6;

export type WaveCount = {
	/** Robots that must die, not counting Tanks and bosses. */
	robots: number;
	/** Tanks and bosses (a robot with UseBossHealthBar). */
	bosses: number;
};

/** A TFBot's own value for a key, or the one its templates give it. */
export function inherited(bot: Kv, key: string, templates: Map<string, Kv>, depth = 0): string | undefined {
	const own = str(get(bot, key));
	if (own !== undefined) {
		return own;
	}
	const name = str(get(bot, "Template"));
	const template = name && depth < TEMPLATE_DEPTH ? templates.get(lower(name)) : undefined;
	return template ? inherited(template, key, templates, depth + 1) : undefined;
}

/** Every attribute a TFBot ends up with, through its templates, in lower case. */
export function botAttributes(bot: Kv, templates: Map<string, Kv>, depth = 0): string[] {
	const name = str(get(bot, "Template"));
	const fromTemplate =
		name && depth < TEMPLATE_DEPTH && templates.has(lower(name))
			? botAttributes(templates.get(lower(name)) as Kv, templates, depth + 1)
			: [];
	const events = block(get(bot, "EventChangeAttributes"));
	const defaults = events ? (block(get(events, "Default")) ?? []) : [];
	return [
		...fromTemplate,
		...getAll(bot, "Attributes").filter((value) => typeof value === "string"),
		...getAll(defaults, "Attributes").filter((value) => typeof value === "string"),
	].map((value) => lower(value as string));
}

/** True when the spawner sends a Tank or a boss, anywhere inside it. */
function sendsBoss(kv: Kv, templates: Map<string, Kv>): boolean {
	for (const [key, value] of kv) {
		const body = block(value);
		if (!body) {
			continue;
		}
		const name = lower(key);
		if (name === "tank") {
			return true;
		}
		if (name === "tfbot" && botAttributes(body, templates).includes("usebosshealthbar")) {
			return true;
		}
		if ((name === "squad" || name === "randomchoice" || name === "mob") && sendsBoss(body, templates)) {
			return true;
		}
	}
	return false;
}

/** A WaveSpawn's TotalCount as a whole number; 0 when it has none. */
export function totalCount(waveSpawn: Kv): number {
	const total = Math.floor(Number(str(get(waveSpawn, "TotalCount")) ?? 0));
	return Number.isFinite(total) && total > 0 ? total : 0;
}

/** True for a WaveSpawn that keeps sending robots until the wave ends (Support). */
export const isSupport = (waveSpawn: Kv) => str(get(waveSpawn, "Support")) !== undefined;

/** The robots and bosses of one Wave block: every WaveSpawn that must die. */
export function countWave(wave: Kv, templates: Map<string, Kv>): WaveCount {
	const counts: WaveCount = { bosses: 0, robots: 0 };
	for (const value of getAll(wave, "WaveSpawn")) {
		const body = block(value);
		if (!body || isSupport(body)) {
			continue;
		}
		const total = totalCount(body);
		if (sendsBoss(body, templates)) {
			counts.bosses += total;
		} else {
			counts.robots += total;
		}
	}
	return counts;
}

/** A WaveSpawn that sends robots until the wave ends: Support, but not Support Limited. */
const isUnlimitedSupport = (waveSpawn: Kv) => {
	const support = str(get(waveSpawn, "Support"));
	return support !== undefined && support !== "0" && lower(support) !== "limited";
};

/** The lower-case names a WaveSpawn waits for. */
const waitsFor = (waveSpawn: Kv): string[] =>
	["WaitForAllDead", "WaitForAllSpawned"].map((key) => lower(str(get(waveSpawn, key)) ?? "")).filter((name) => name !== "");

const nameOf = (waveSpawn: Kv) => lower(str(get(waveSpawn, "Name")) ?? "");

/** True when a WaveSpawn waits, through other WaveSpawns, for its own group. */
function waitsInCircle(spawn: Kv, spawns: readonly Kv[]): boolean {
	const own = nameOf(spawn);
	const seen = new Set(waitsFor(spawn));
	for (const name of seen) {
		for (const next of spawns.filter((other) => nameOf(other) === name).flatMap(waitsFor)) {
			seen.add(next);
		}
	}
	return own !== "" && seen.has(own);
}

type WaitIssues = {
	/**
	 * A WaveSpawn whose robots must die never starts: the wave never ends, or
	 * ends without those robots.
	 */
	locks: string[];
	/** Harmless: a WaveSpawn starts without waiting, or a Support one never starts. */
	notes: string[];
};

/**
 * What TF2 would get wrong in a schedule's WaitForAllDead and WaitForAllSpawned,
 * one line each. TF2 matches the name, in any case, against every WaveSpawn of
 * the wave, the waiting one too: a WaveSpawn that waits on its own name, or on
 * a group with an unlimited Support WaveSpawn in it, never starts, and one that
 * waits on a name no WaveSpawn has does not wait at all. Groups that wait on
 * each other never start either. A WaveSpawn that never starts and is not
 * unlimited Support is a lock: TF2 leaves waiting WaveSpawns out when it looks
 * whether a wave is over, but unlimited Support that does not wait is only done
 * once all the others are. So the wave never ends with such Support in it, and
 * ends without the missing robots when it has none.
 */
export function waitIssues(schedule: Kv): WaitIssues {
	const issues: WaitIssues = { locks: [], notes: [] };
	blocks(schedule, "Wave").forEach((wave, index) => {
		const spawns = blocks(wave, "WaveSpawn");
		for (const spawn of spawns) {
			const own = nameOf(spawn);
			for (const key of ["WaitForAllDead", "WaitForAllSpawned"]) {
				const target = str(get(spawn, key));
				if (target === undefined || target === "") {
					continue;
				}
				const group = spawns.filter((other) => nameOf(other) === lower(target));
				const where = `wave ${index + 1}, WaveSpawn ${own === "" ? "without a Name" : `"${own}"`}`;
				const stuck = isUnlimitedSupport(spawn) ? issues.notes : issues.locks;
				if (group.length === 0) {
					issues.notes.push(`${where}: ${key} "${target}" names no WaveSpawn of the wave, so it does not wait`);
				} else if (own === lower(target)) {
					stuck.push(`${where}: ${key} "${target}" is its own Name, so it never starts`);
				} else if (group.some(isUnlimitedSupport)) {
					stuck.push(`${where}: ${key} "${target}" includes a Support WaveSpawn that never ends, so it never starts`);
				} else if (waitsInCircle(spawn, spawns)) {
					stuck.push(`${where}: ${key} "${target}" waits for this WaveSpawn's own group, so neither ever starts`);
				}
			}
		}
	});
	return issues;
}

/**
 * The names WaveSpawns of a wave wait for that no WaveSpawn of it has, one line
 * each ('wave 6: "w6c"'), so those robots come before their time. Unlimited
 * Support is left out: it only comes along earlier.
 */
export function missingWaits(schedule: Kv): string[] {
	const missing = blocks(schedule, "Wave").flatMap((wave, index) => {
		const spawns = blocks(wave, "WaveSpawn");
		const names = new Set(spawns.map(nameOf));
		return spawns
			.filter((spawn) => !isUnlimitedSupport(spawn))
			.flatMap(waitsFor)
			.filter((name) => !names.has(name))
			.map((name) => `wave ${index + 1}: "${name}"`);
	});
	return [...new Set(missing)];
}

/** The blocks that say what a WaveSpawn sends. */
const SPAWNERS: ReadonlySet<string> = new Set(["mob", "randomchoice", "sentrygun", "squad", "tank", "tfbot"]);

/**
 * The WaveSpawns with more than one spawner side by side, one line each. TF2
 * keeps only the last; several robots need a Squad or a RandomChoice.
 */
export function extraSpawners(schedule: Kv): string[] {
	return blocks(schedule, "Wave").flatMap((wave, index) =>
		blocks(wave, "WaveSpawn").flatMap((spawn) => {
			const count = spawn.filter(([key, value]) => SPAWNERS.has(lower(key)) && block(value)).length;
			return count > 1 ? [`wave ${index + 1}: "${nameOf(spawn)}" has ${count} spawners, and TF2 keeps the last`] : [];
		})
	);
}

/** The robots a TF2 server lets into a wave at once (tf_mvm_max_invaders). */
const MAX_INVADERS = 22;

/** A key TF2 reads as a number: the last one given, as TF2 keeps that. */
function lastNumber(kv: Kv, key: string, fallback: number): number {
	const value = Number.parseInt(str(getAll(kv, key).at(-1)) ?? "", 10);
	return Number.isNaN(value) ? fallback : value;
}

/** The robots of the biggest Squad a spawner may send, anywhere inside it. */
function squadSize(kv: Kv): number {
	return Math.max(0, ...kv.map(([key, value]) => {
		const body = block(value);
		if (!body) {
			return 0;
		}
		return lower(key) === "squad" ? blocks(body, "TFBot").length + blocks(body, "RandomChoice").length : squadSize(body);
	}));
}

/**
 * The WaveSpawns whose robots can never all come, so their wave never ends,
 * one line each. TF2 (CWaveSpawnPopulator::Update in tf_populators.cpp) sends
 * a group only when MaxActive has room for all of SpawnCount, and when the
 * whole group fits under the server's robot limit; a Squad needs a free robot
 * for each of its members. A TotalCount that SpawnCount does not divide is
 * fine: TF2 sends one group too many. A WaveSpawn without a spawner is fine
 * too: it is done at once, and missions use it as a timer. Support is left
 * out, as no wave waits for all of it.
 */
export function spawnLocks(schedule: Kv): string[] {
	return blocks(schedule, "Wave").flatMap((wave, index) =>
		blocks(wave, "WaveSpawn").flatMap((spawn) => {
			if (isSupport(spawn)) {
				return [];
			}
			const own = nameOf(spawn);
			const where = `wave ${index + 1}, WaveSpawn ${own === "" ? "without a Name" : `"${own}"`}`;
			const group = lastNumber(spawn, "SpawnCount", 1);
			const active = lastNumber(spawn, "MaxActive", 999);
			const squad = squadSize(spawn);
			const locks: string[] = [];
			if (group > active) {
				locks.push(`${where}: SpawnCount ${group} is more than MaxActive ${active}, so it never sends a robot`);
			}
			if (group > MAX_INVADERS) {
				locks.push(`${where}: SpawnCount ${group} is more than the ${MAX_INVADERS} robots a server has, so it never sends a robot`);
			}
			if (squad > MAX_INVADERS) {
				locks.push(`${where}: its Squad of ${squad} is more than the ${MAX_INVADERS} robots a server has, so it never comes`);
			}
			return locks;
		})
	);
}

/** The waits that stop a wave from ending (waitIssues' locks). */
export const waitProblems = (schedule: Kv): string[] => waitIssues(schedule).locks;
