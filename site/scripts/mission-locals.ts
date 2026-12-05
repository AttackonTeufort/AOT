// Which robots a mission sends, for the site's line-up: every kind of robot
// that can walk out in it, in its waves or as support (Snipers, Spies, Sentry
// Busters). Read from the mission file by scripts/missions.ts.

import { block, get, type Kv, lower, str } from "../../tools/popfile-kv";
import { botAttributes, inherited } from "../../tools/popfile-waves";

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
