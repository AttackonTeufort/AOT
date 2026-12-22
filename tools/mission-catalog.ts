// Writes the mission list an AOT server offers,
// addons/sourcemod/configs/aot/missions.cfg: every mission AOT ships in
// scripts/population and every mission TF2 ships itself (the list in
// tools/tf2-missions.json, made by tools/tf2-missions.ts). The plugin reads it
// to offer every mission on every map; the checks of every mission on every
// map read it too (tools/mission-list.ts).
//
//   bun tools/mission-catalog.ts           write the file
//   bun tools/mission-catalog.ts --check   fail when the file is out of date (tools/ci.ts)
//
// A shipped mission that cannot run fails both: it would be offered and then
// refused. So do two missions of a map that read the same in its menu
// (tools/mission-names.ts). The templates kept out of the release (assets/_popfiles/popfiles)
// are named with the reason, so they are not forgotten.

import { existsSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { join, relative } from "node:path";

import { MISSION_CATALOG, repoRoot } from "./aot-files";
import { readMapFiles } from "./map-files";
import { nameProblems, tf2Spelling } from "./mission-names";
import { type MissionSurvey, ORIGINALS_DIR, POPULATION_DIR, surveyMission } from "./mission-survey";

/** TF2's own missions: every server has them, so only their names and counts are kept here. */
export const TF2_MISSIONS = "tools/tf2-missions.json";

/** The tiers, easiest first; the list is sorted this way and a mission of no tier comes last. */
export const TIERS = ["norm", "int", "adv", "exp", "666"] as const;

export type CatalogMission = {
	/** The name AOT_LoadMission takes: the file's name without .pop. */
	name: string;
	label: string;
	/** One of TIERS, or "" when the name does not say. */
	tier: string;
	/** "aot": shipped in scripts/population; "tf2": TF2's own file, in its VPKs. */
	source: "aot" | "tf2";
	waves: number;
	/** Every robot the mission sends, bosses too, not Tanks; a Support WaveSpawn counts once. */
	robots: number;
	tanks: number;
	/** The one map a mission is made for (ctf_2fort_adv_overclock: ctf_2fort); "" for every map. */
	map: string;
};

/** The counts the list keeps for a mission. */
export function missionCounts(survey: MissionSurvey): Pick<CatalogMission, "waves" | "robots" | "tanks"> {
	return {
		robots: survey.waves.reduce((sum, wave) => sum + wave.sent, 0),
		tanks: survey.waves.reduce((sum, wave) => sum + wave.tanks, 0),
		waves: survey.waves.length,
	};
}

const isTier = (word: string) => (TIERS as readonly string[]).includes(word);

/**
 * What a file's name says: <tier>_<name> is a template for every map,
 * <map>_<tier>_<name> a mission made for one map. "adv_bone_shaker" is
 * "Bone Shaker", tier adv, every map.
 */
export function readMissionName(name: string): Pick<CatalogMission, "label" | "map" | "tier"> {
	const words = name.split("_");
	const at = words.findIndex((word, index) => isTier(word) && index < words.length - 1);
	const tier = at >= 0 ? (words[at] as string) : "";
	const label = words
		.slice(at + 1)
		.filter(Boolean)
		.map((word) => (word[0] ?? "").toUpperCase() + word.slice(1))
		.join(" ");
	return { label, map: at > 0 ? words.slice(0, at).join("_") : "", tier };
}

const popfiles = (folder: string) =>
	existsSync(folder)
		? readdirSync(folder)
				.filter((name) => name.toLowerCase().endsWith(".pop"))
				.sort()
		: [];

/**
 * Every mission AOT ships: the files in scripts/population that have waves,
 * not the robot_*.pop files other missions name with #base. problems names
 * each shipped file that cannot run.
 */
export function aotMissions(root: string = repoRoot): { missions: CatalogMission[]; problems: string[] } {
	const missions: CatalogMission[] = [];
	const problems: string[] = [];
	const folder = join(root, POPULATION_DIR);
	for (const file of popfiles(folder).filter((name) => !/^robot_/i.test(name))) {
		const survey = surveyMission(join(folder, file), root);
		if (survey.kind !== "mission") {
			continue;
		}
		for (const problem of survey.problems) problems.push(`${file}: ${problem}`);
		if (survey.waves.length === 0) problems.push(`${file}: no waves`);
		missions.push({ name: survey.name, ...readMissionName(survey.name), source: "aot", ...missionCounts(survey) });
	}
	return { missions, problems };
}

/** TF2's own missions, from tools/tf2-missions.json. */
export function tf2Missions(file: string = join(repoRoot, TF2_MISSIONS)): CatalogMission[] {
	const list = JSON.parse(readFileSync(file, "utf8")) as Omit<CatalogMission, "map" | "source">[];
	return list.map((mission) => {
		const whole = (value: unknown) => Number.isInteger(value) && (value as number) >= 0;
		if (!/^mvm_[a-z0-9_]+$/.test(mission.name) || !(mission.tier === "" || isTier(mission.tier)) || !whole(mission.waves) || !whole(mission.robots) || !whole(mission.tanks)) {
			throw new Error(`${TF2_MISSIONS}: ${JSON.stringify(mission)} is not a TF2 mission (name mvm_*, a tier, whole counts)`);
		}
		// TF2's missions are made for its MvM maps, but AOT plays them anywhere.
		return { label: mission.label, map: "", name: mission.name, robots: mission.robots, source: "tf2" as const, tanks: mission.tanks, tier: mission.tier, waves: mission.waves };
	});
}

/** Tier (norm, int, adv, exp, 666, then any other), then label, then name. */
export function sortCatalog(missions: readonly CatalogMission[]): CatalogMission[] {
	const rank = (tier: string) => (isTier(tier) ? TIERS.indexOf(tier as (typeof TIERS)[number]) : TIERS.length);
	const order = (a: string, b: string) => (a < b ? -1 : a > b ? 1 : 0);
	return [...missions].sort((a, b) => rank(a.tier) - rank(b.tier) || order(a.label.toLowerCase(), b.label.toLowerCase()) || order(a.name, b.name));
}

/** KeyValues has no escape the plugin reads back the same: a label keeps no " or \. */
const plain = (text: string) => text.replaceAll(/["\\]/g, "").trim();

/** The file's text. */
export function formatCatalog(missions: readonly CatalogMission[]): string {
	const lines = [
		"// The missions an AOT server offers, on every map unless \"map\" names one.",
		"// Written by bun tools/mission-catalog.ts from scripts/population and",
		`// ${TF2_MISSIONS}; do not edit it by hand.`,
		'"missions"',
		"{",
	];
	for (const mission of sortCatalog(missions)) {
		const fields: [string, string | number][] = [
			["label", plain(mission.label)],
			["tier", mission.tier],
			["source", mission.source],
			["waves", mission.waves],
			["robots", mission.robots],
			["tanks", mission.tanks],
			["map", mission.map],
		];
		lines.push(`\t"${mission.name}"`, "\t{", ...fields.map(([key, value]) => `\t\t"${key}"\t"${value}"`), "\t}");
	}
	lines.push("}", "");
	return lines.join("\n");
}

/** The templates kept out of the release, each with why it cannot run. */
export function leftOut(root: string = repoRoot): { name: string; reason: string }[] {
	const folder = join(root, ORIGINALS_DIR);
	return popfiles(folder).map((file) => {
		const survey = surveyMission(join(folder, file), root);
		const reason =
			survey.missingBases.length > 0
				? `#base ${survey.missingBases.join(", ")}: in neither ${POPULATION_DIR} nor TF2`
				: (survey.problems[0] ?? "no problem found: it could ship");
		return { name: survey.name, reason };
	});
}

/** The whole list, failing on a shipped mission that cannot run or a name given twice. */
export function buildCatalog(root: string = repoRoot): CatalogMission[] {
	const { missions, problems } = aotMissions(root);
	if (problems.length > 0) {
		throw new Error(`these missions in ${POPULATION_DIR} cannot run, so they cannot be offered:\n  ${problems.join("\n  ")}`);
	}
	const all = [...missions, ...tf2Missions(join(root, TF2_MISSIONS))];
	const seen = new Set<string>();
	for (const mission of all) {
		if (seen.has(mission.name.toLowerCase())) throw new Error(`mission ${mission.name} is listed twice`);
		seen.add(mission.name.toLowerCase());
	}
	return tf2Spelling(all);
}

async function main(argv: readonly string[]) {
	const check = argv.includes("--check");
	const unknown = argv.filter((arg) => arg !== "--check");
	if (unknown.length > 0) throw new Error(`unknown option ${unknown.join(" ")}; usage: bun tools/mission-catalog.ts [--check]`);
	const missions = buildCatalog();
	const unclear = nameProblems(missions, await readMapFiles(repoRoot));
	if (unclear.length > 0) throw new Error(`players could not tell these missions apart:\n  ${unclear.join("\n  ")}`);
	const text = formatCatalog(missions);
	const target = join(repoRoot, MISSION_CATALOG);
	const aot = missions.filter((mission) => mission.source === "aot");
	const summary = `${missions.length} missions (${aot.length} shipped by AOT, ${aot.filter((mission) => mission.map !== "").length} of them made for one map; ${missions.length - aot.length} of TF2's own)`;
	if (check) {
		// A Windows checkout has the file with CRLF; the text is the same.
		const current = existsSync(target) ? readFileSync(target, "utf8").replaceAll("\r\n", "\n") : "";
		if (current !== text) {
			throw new Error(`${MISSION_CATALOG} is out of date: run bun tools/mission-catalog.ts and commit it`);
		}
		console.log(`${MISSION_CATALOG} is up to date: ${summary}`);
	} else {
		writeFileSync(target, text);
		console.log(`wrote ${relative(process.cwd(), target) || target}: ${summary}`);
	}
	const kept = leftOut();
	console.log(`${kept.length} templates are kept out of the release (${ORIGINALS_DIR}), as they cannot run:`);
	for (const { name, reason } of kept) console.log(`  ${name}: ${reason}`);
}

if (import.meta.main) {
	try {
		await main(process.argv.slice(2));
	} catch (error) {
		console.error(error instanceof Error ? error.message : String(error));
		process.exitCode = 1;
	}
}
