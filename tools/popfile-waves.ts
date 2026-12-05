// What a wave of a population file sends, counted the way the site and the
// mission reader both show it: the robots that must die, and Tanks and bosses
// apart. Used by tools/mission-survey.ts and site/scripts/missions.ts.

import { block, get, getAll, type Kv, lower, str } from "./popfile-kv";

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
