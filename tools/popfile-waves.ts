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
export function sendsBoss(kv: Kv, templates: Map<string, Kv>): boolean {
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

export type WaitIssues = {
	/** A WaveSpawn whose robots must die never starts: the wave never ends. */
	locks: string[];
	/** Harmless: a WaveSpawn starts without waiting, or a Support one never starts. */
	notes: string[];
};

/**
 * What TF2 would get wrong in a schedule's WaitForAllDead and WaitForAllSpawned,
 * one line each. TF2 matches the name, in any case, against every WaveSpawn of
 * the wave, the waiting one too: a WaveSpawn that waits on its own name, or on
 * a group with an unlimited Support WaveSpawn in it, never starts, and one that
 * waits on a name no WaveSpawn has does not wait at all. Only a WaveSpawn that
 * never starts and is not unlimited Support stops the wave from ending (TF2
 * ends a wave when every WaveSpawn but those is done), so only that is a lock.
 */
export function waitIssues(schedule: Kv): WaitIssues {
	const issues: WaitIssues = { locks: [], notes: [] };
	blocks(schedule, "Wave").forEach((wave, index) => {
		const spawns = blocks(wave, "WaveSpawn");
		for (const spawn of spawns) {
			const own = lower(str(get(spawn, "Name")) ?? "");
			for (const key of ["WaitForAllDead", "WaitForAllSpawned"]) {
				const target = str(get(spawn, key));
				if (target === undefined || target === "") {
					continue;
				}
				const group = spawns.filter((other) => lower(str(get(other, "Name")) ?? "") === lower(target));
				const where = `wave ${index + 1}, WaveSpawn ${own === "" ? "without a Name" : `"${own}"`}`;
				const stuck = isUnlimitedSupport(spawn) ? issues.notes : issues.locks;
				if (group.length === 0) {
					issues.notes.push(`${where}: ${key} "${target}" names no WaveSpawn of the wave, so it does not wait`);
				} else if (own === lower(target)) {
					stuck.push(`${where}: ${key} "${target}" is its own Name, so it never starts`);
				} else if (group.some(isUnlimitedSupport)) {
					stuck.push(`${where}: ${key} "${target}" includes a Support WaveSpawn that never ends, so it never starts`);
				}
			}
		}
	});
	return issues;
}

/** The waits that stop a wave from ending (waitIssues' locks). */
export const waitProblems = (schedule: Kv): string[] => waitIssues(schedule).locks;
