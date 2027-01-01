// Lists TF2's own missions for the mission list (tools/mission-catalog.ts):
// every scripts/population/mvm_*.pop inside TF2's packages, with the name
// and the tier TF2 shows (scripts/items/items_game.txt, resource/tf_english.txt)
// and the counts the list keeps. TF2's robot_*.pop files are templates other
// missions name with #base, not missions. Run it against a TF2 install when
// TF2 changes its missions, and commit the result:
//
//   bun tools/tf2-missions.ts <TF2's tf folder> [--out tools/tf2-missions.json]
//
// Only the list is kept in the repo: every server has TF2's files already.

import { existsSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";

import { repoRoot } from "./aot-files";
import { missionCounts, TF2_MISSIONS } from "./mission-catalog";
import { NEVER_ENDS, POPULATION_DIR, surveyMission } from "./mission-survey";
import { block, get, type Kv, lower, parseKv, str } from "./popfile-kv";
import { readVpk, readVpkFile } from "./vpk";

/** items_game.txt's difficulty, as the list's tier. */
const TIER_OF: Record<string, string> = { advanced: "adv", expert: "exp", haunted: "666", intermediate: "int", normal: "norm" };
/** What a mission's name says when items_game.txt does not list it (mvm_ghost_town_666). */
const NAME_TIER: Record<string, string> = { "666": "666", advanced: "adv", expert: "exp", intermediate: "int" };

/** One block of a large KeyValues file, by its key, without reading the rest. */
export function kvSection(text: string, key: string): Kv {
	const start = text.indexOf(`"${key}"`);
	if (start < 0) return [];
	let depth = 0;
	let quoted = false;
	for (let at = text.indexOf("{", start); at >= 0 && at < text.length; at++) {
		const c = text[at];
		if (!quoted && c === "/" && text[at + 1] === "/") {
			at = text.indexOf("\n", at);
			if (at < 0) return [];
		} else if (c === '"') quoted = !quoted;
		else if (!quoted && c === "{") depth += 1;
		else if (!quoted && c === "}" && --depth === 0) {
			return block(get(parseKv(text.slice(start, at + 1)).root, key)) ?? [];
		}
	}
	return [];
}

/** A localisation file's strings by lower-case token. TF2's are UTF-16. */
export function readStrings(bytes: Uint8Array): Map<string, string> {
	const text = bytes[0] === 0xff && bytes[1] === 0xfe ? new TextDecoder("utf-16le").decode(bytes) : new TextDecoder().decode(bytes);
	const strings = new Map<string, string>();
	for (const match of text.matchAll(/^\s*"([^"]+)"\s+"((?:[^"\\]|\\.)*)"/gm)) {
		const token = lower(match[1] as string);
		if (!strings.has(token)) strings.set(token, (match[2] as string).replaceAll(/\\(.)/g, "$1"));
	}
	return strings;
}

type Tf2Mission = { name: string; label: string; tier: string; waves: number; robots: number; tanks: number };

/** Name and tier of each mission items_game.txt lists, and each map's name for the rest. */
function missionNames(tf: string) {
	const items = readFileSync(join(tf, "scripts/items/items_game.txt"), "utf8");
	const strings = readStrings(readFileSync(join(tf, "resource/tf_english.txt")));
	const say = (token: string | undefined) => (token ? (strings.get(lower(token.replace(/^#/, ""))) ?? "") : "");
	const missions = new Map<string, { label: string; tier: string }>();
	const maps = new Map<string, string>();
	for (const [map, body] of kvSection(items, "mvm_maps")) {
		const mapKv = block(body) ?? [];
		maps.set(lower(map), say(str(get(mapKv, "display_name"))));
		for (const [name, mission] of block(get(mapKv, "missions")) ?? []) {
			const kv = block(mission) ?? [];
			missions.set(lower(name), { label: say(str(get(kv, "display_name"))), tier: TIER_OF[lower(str(get(kv, "difficulty")) ?? "")] ?? "" });
		}
	}
	return (name: string) => {
		const listed = missions.get(name);
		if (listed?.label) return listed;
		// Not listed: the map's name and what the file's name adds (mvm_ghost_town_666: Ghost Town 666).
		const map = [...maps.keys()].filter((key) => name.startsWith(`${key}_`)).sort((a, b) => b.length - a.length)[0] ?? "";
		const rest = name.slice(map.length + 1);
		const label = [maps.get(map) ?? "", rest.replaceAll("_", " ")].filter(Boolean).join(" ");
		return { label, tier: listed?.tier || (NAME_TIER[rest.replace(/\d+$/, "")] ?? NAME_TIER[rest] ?? "") };
	};
}

/** Copies TF2's population files (missions and robot templates) out of its packages, into <into>/scripts/population. */
function extractPopulation(tf: string, into: string): string[] {
	const folder = join(into, POPULATION_DIR);
	mkdirSync(folder, { recursive: true });
	const names: string[] = [];
	for (const dir of readdirSync(tf).filter((name) => /_dir\.vpk$/i.test(name))) {
		const vpk = readVpk(join(tf, dir));
		for (const [path, entry] of vpk.entries) {
			const name = /^scripts\/population\/([^/]+\.pop)$/.exec(path)?.[1];
			if (name === undefined) continue;
			writeFileSync(join(folder, name), readVpkFile(vpk, entry));
			names.push(name);
		}
	}
	return names.sort();
}

export function listTf2Missions(tf: string): Tf2Mission[] {
	const work = mkdtempSync(join(tmpdir(), "tf2-missions-"));
	try {
		const files = extractPopulation(tf, work).filter((name) => /^mvm_.*\.pop$/.test(name));
		if (files.length === 0) throw new Error(`no scripts/population/mvm_*.pop in the packages of ${tf}`);
		const nameOf = missionNames(tf);
		return files.map((file) => {
			const survey = surveyMission(join(work, POPULATION_DIR, file), work);
			// TF2 plays its own missions as they are: how their waves end is not for this list.
			const problems = survey.problems.filter((problem) => !problem.endsWith(NEVER_ENDS));
			if (problems.length > 0) throw new Error(`${file}: ${problems.join("; ")}`);
			return { name: survey.name, ...nameOf(survey.name), ...missionCounts(survey) };
		});
	} finally {
		rmSync(work, { force: true, recursive: true });
	}
}

function main(argv: readonly string[]) {
	const tf = argv[0];
	const outAt = argv.indexOf("--out");
	const out = resolve(outAt >= 0 ? (argv[outAt + 1] ?? "") : join(repoRoot, TF2_MISSIONS));
	if (!tf || !existsSync(join(tf, "scripts/items/items_game.txt"))) {
		throw new Error("usage: bun tools/tf2-missions.ts <TF2's tf folder> [--out tools/tf2-missions.json]");
	}
	const missions = listTf2Missions(resolve(tf));
	writeFileSync(out, `${JSON.stringify(missions, null, "\t")}\n`);
	console.log(`${missions.length} TF2 missions in ${out}:`);
	for (const m of missions) console.log(`  ${m.name}: ${m.label} (${m.tier || "no tier"}), ${m.waves} waves, ${m.robots} robots, ${m.tanks} tanks`);
}

if (import.meta.main) {
	try {
		main(process.argv.slice(2));
	} catch (error) {
		console.error(error instanceof Error ? error.message : String(error));
		process.exitCode = 1;
	}
}
