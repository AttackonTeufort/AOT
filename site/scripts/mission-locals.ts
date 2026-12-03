// Which robots a mission sends, for the site's line-up: every kind of robot
// that can walk out in it, in its waves or as support (Snipers, Spies, Sentry
// Busters). Read from the mission file by scripts/missions.ts.

import { block, get, getAll, type Kv, lower, str } from "./popfile-kv";

/** TF2's class names in a population file, as the site's robot ids. */
const CLASS_IDS: Record<string, string> = {
	demoman: "demo",
	engineer: "engineer",
	heavy: "heavy",
	heavyweapons: "heavy",
	medic: "medic",
	pyro: "pyro",
	scout: "scout",
	sniper: "sniper",
	soldier: "soldier",
	spy: "spy",
};

/** A TFBot's own value for a key, or the one its templates give it. */
function inherited(
	bot: Kv,
	key: string,
	templates: Map<string, Kv>,
	depth = 0
): string | undefined {
	const own = str(get(bot, key));
	if (own !== undefined) {
		return own;
	}
	const name = str(get(bot, "Template"));
	const template = name && depth < 6 ? templates.get(lower(name)) : undefined;
	return template ? inherited(template, key, templates, depth + 1) : undefined;
}

/** Every attribute a TFBot ends up with, through its templates. */
export function botAttributes(
	bot: Kv,
	templates: Map<string, Kv>,
	depth = 0
): string[] {
	const name = str(get(bot, "Template"));
	const fromTemplate =
		name && depth < 6 && templates.has(lower(name))
			? botAttributes(templates.get(lower(name)) as Kv, templates, depth + 1)
			: [];
	const events = block(get(bot, "EventChangeAttributes"));
	const defaults = events ? (block(get(events, "Default")) ?? []) : [];
	return [
		...fromTemplate,
		...getAll(bot, "Attributes").filter((v) => typeof v === "string"),
		...getAll(defaults, "Attributes").filter((v) => typeof v === "string"),
	].map((v) => lower(v as string));
}

function collect(kv: Kv, templates: Map<string, Kv>, found: Set<string>) {
	for (const [key, value] of kv) {
		const body = block(value);
		if (!body) {
			continue;
		}
		const name = lower(key);
		if (name === "templates") {
			// Definitions, not robots: a template counts once a wave uses it.
			continue;
		}
		if (name === "tank") {
			found.add("tank");
		} else if (
			name === "mission" &&
			lower(str(get(body, "Objective")) ?? "") === "destroysentries"
		) {
			found.add("sentry_buster");
		} else if (name === "tfbot") {
			const id = CLASS_IDS[lower(inherited(body, "Class", templates) ?? "")];
			if (id) {
				const giant = botAttributes(body, templates).includes("miniboss");
				found.add(giant ? `${id}_giant` : id);
			}
		} else {
			collect(body, templates, found);
		}
	}
}

/** The robots a mission's schedule sends, as sorted ids: "scout",
 * "heavy_giant", "sentry_buster", "tank". */
export function missionLocals(schedule: Kv, templates: Map<string, Kv>): string[] {
	const found = new Set<string>();
	collect(schedule, templates, found);
	return [...found].sort();
}
