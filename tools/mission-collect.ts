// Turns the logs of in-game sweep runs (tools/mission-lane.sh, one or many
// lanes) into one table of every mission on every map, with the counts:
//
//   bun tools/mission-collect.ts <log> [<log> ...] [--catalogue <missions.cfg>]
//       [--maps <file or a,b,c>] [--out <csv>]
//
// The table has one row per mission, map and check:
//   load  the sweep loaded it (host-check --sweep): TF2 runs its file and
//         counts the catalogue's waves, and the console did not complain;
//   play  a run with that mission (host-check --mission, or the map's own):
//         wave 1 started and the robots left their spawn.
// A server that stopped on a mission fails it ("crash"). With --catalogue
// and --maps, every pair the catalogue offers and no log has is a "not run"
// row, so the table shows what is left to run. A log given later wins over an
// earlier one for the same row, so a rerun replaces what it ran again.

import { existsSync, readFileSync } from "node:fs";
import { mkdir, writeFile } from "node:fs/promises";
import { dirname, join, relative, resolve } from "node:path";

import { repoRoot } from "./aot-files";
import { isOffered, readCatalogue } from "./mission-list";

export type Row = { mission: string; map: string; check: "load" | "play"; result: "pass" | "fail" | "not run"; waves: string; detail: string };

const FINAL = /(?:^|\| )SWEEP map=(\S+) mission=(\S+) result=(pass|fail) waves=(-?\d+\/-?\d+) reason=(.*)$/;
const PLUGIN = /\[HOSTCHECK\] SWEEP map=(\S+) mission=(\S+) result=(pass|fail) waves=(-?\d+\/-?\d+) reason=(.*)$/;
const CRASH = /(?:^|\| )CRASH (\S+)(?: mission=(\S+))?: (.*)$/;
const PLAY = /(?:^|\| )(pass|FAIL) {2}([^\s,:]+): mission (\S+), (wave 1 .*)$/;

const key = (row: Pick<Row, "mission" | "map" | "check">) => `${row.mission.toLowerCase()} ${row.map.toLowerCase()} ${row.check}`;

/**
 * The rows of one log. The host check's own SWEEP lines, which add what the
 * console said, win over the plugin's lines for the same mission and map.
 */
export function readLog(text: string): Row[] {
	const rows = new Map<string, Row>();
	const fromPlugin = new Set<string>();
	for (const line of text.split(/\r?\n/)) {
		const final = FINAL.exec(line);
		const plugin = final ? null : PLUGIN.exec(line);
		const sweep = final ?? plugin;
		if (sweep) {
			const row: Row = { check: "load", detail: (sweep[5] as string).trim(), map: sweep[1] as string, mission: sweep[2] as string, result: sweep[3] as "pass" | "fail", waves: sweep[4] as string };
			if (plugin && rows.has(key(row)) && !fromPlugin.has(key(row))) continue;
			if (plugin) fromPlugin.add(key(row));
			else fromPlugin.delete(key(row));
			rows.set(key(row), row);
			continue;
		}
		const crash = CRASH.exec(line);
		if (crash?.[2]) {
			const row: Row = { check: "load", detail: `crash: ${crash[3]}`, map: crash[1] as string, mission: crash[2], result: "fail", waves: "" };
			rows.set(key(row), row);
			continue;
		}
		const play = PLAY.exec(line);
		if (play && play[3] !== "none") {
			const row: Row = { check: "play", detail: play[4] as string, map: play[2] as string, mission: play[3] as string, result: play[1] === "pass" ? "pass" : "fail", waves: "" };
			rows.set(key(row), row);
		}
	}
	return [...rows.values()];
}

/** Every log's rows, a later log winning; with missions and maps, the pairs no log has as "not run". */
export function collect(texts: readonly string[], offered: { mission: string; map: string }[] = []): Row[] {
	const rows = new Map<string, Row>();
	for (const text of texts) {
		for (const row of readLog(text)) rows.set(key(row), row);
	}
	for (const pair of offered) {
		const row: Row = { check: "load", detail: "", map: pair.map, mission: pair.mission, result: "not run", waves: "" };
		if (!rows.has(key(row))) rows.set(key(row), row);
	}
	return [...rows.values()].sort((a, b) => a.mission.localeCompare(b.mission) || a.map.localeCompare(b.map) || a.check.localeCompare(b.check));
}

const csvField = (text: string) => (/[",\r\n]/.test(text) ? `"${text.replaceAll('"', '""')}"` : text);

export function collectCsv(rows: readonly Row[]): string {
	return `mission,map,check,result,waves,detail\n${rows.map((row) => [row.mission, row.map, row.check, row.result, row.waves, row.detail].map(csvField).join(",")).join("\n")}\n`;
}

/** The counts, and the missions and maps that fail most. */
export function collectSummary(rows: readonly Row[]): string[] {
	const lines: string[] = [];
	for (const check of ["load", "play"] as const) {
		const of = rows.filter((row) => row.check === check);
		if (of.length === 0) continue;
		const count = (result: Row["result"]) => of.filter((row) => row.result === result).length;
		lines.push(`${check}: ${count("pass")} pass, ${count("fail")} fail, ${count("not run")} not run (${of.length} pairs)`);
	}
	const fails = rows.filter((row) => row.result === "fail");
	const most = (field: "mission" | "map") => {
		const counts = new Map<string, number>();
		for (const row of fails) counts.set(row[field], (counts.get(row[field]) ?? 0) + 1);
		return [...counts].sort((a, b) => b[1] - a[1]).slice(0, 10).map(([name, count]) => `${name} ${count}`).join(", ");
	};
	if (fails.length > 0) lines.push(`fails by mission: ${most("mission")}`, `fails by map: ${most("map")}`);
	return lines;
}

function readArgs(argv: readonly string[]) {
	const options = { catalogue: "", logs: [] as string[], maps: "", out: join(repoRoot, "dist/mission-sweep.csv") };
	for (let index = 0; index < argv.length; index++) {
		const name = argv[index] as string;
		if (!name.startsWith("--")) {
			options.logs.push(resolve(name));
			continue;
		}
		const value = argv[++index];
		if (value === undefined) throw new Error(`${name} needs a value`);
		if (name === "--catalogue") options.catalogue = resolve(value);
		else if (name === "--maps") options.maps = value;
		else if (name === "--out") options.out = resolve(value);
		else throw new Error(`unknown option ${name}`);
	}
	if (options.logs.length === 0) throw new Error("give at least one lane log");
	return options;
}

async function main() {
	const options = readArgs(process.argv.slice(2));
	const offered: { mission: string; map: string }[] = [];
	if (options.catalogue || options.maps) {
		const missions = readCatalogue(options.catalogue || undefined);
		if (missions === null) throw new Error("--maps needs a catalogue to say which missions each map offers");
		const maps = (existsSync(options.maps) ? readFileSync(options.maps, "utf8") : options.maps).split(/[\s,]+/).filter(Boolean);
		for (const mission of missions) {
			for (const map of maps.filter((name) => isOffered(mission, name))) offered.push({ map, mission: mission.name });
		}
	}
	const rows = collect(options.logs.map((log) => readFileSync(log, "utf8")), offered);
	await mkdir(dirname(options.out), { recursive: true });
	await writeFile(options.out, collectCsv(rows));
	console.log(`${options.logs.length} logs, ${rows.length} rows written to ${relative(process.cwd(), options.out)}`);
	for (const line of collectSummary(rows)) console.log(line);
}

if (import.meta.main) {
	try {
		await main();
	} catch (error) {
		console.error(error instanceof Error ? error.message : String(error));
		process.exitCode = 1;
	}
}
