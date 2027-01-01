// Changes to a map file's text, addons/sourcemod/configs/aot/maps/<map>.ini,
// that keep everything else in it as it was: comments, blank lines, the
// order of the lines and the line ends. A line goes to the end of its
// section, or the section is added at the end of the file.
//
// Each function checks what it is given by the plugin's rules
// (tools/map-files.ts) and throws an Error that says what is wrong, so a bad
// line never reaches a file. Used by the agent tools (tools/agent/).

import { INI_LIMITS, parseMapFile } from "./map-files";
import { missionNameProblem } from "./mission-survey";

export type MapSection = "missions" | "spawns" | "starts" | "remove";

const SAFE_SPAWN = /^[A-Za-z0-9_.-]+$/;
const SECTION = /^\s*\[\s*([^\]]+?)\s*\]\s*(?:[ \t](?:;|\/\/).*)?$/;
const COMMENT = /^\s*(?:;|#|\/\/)/;

/** The text of a new map's file: its heading. */
export function newMapFileText(map: string): string {
	return `; Attack on Teufort: ${map}\n`;
}

type Lines = { end: string; lines: string[] };

/** A file's lines and its line end; the empty line after the last line end is not one of them. */
function split(text: string): Lines {
	const end = text.includes("\r\n") ? "\r\n" : "\n";
	const lines = text.split(/\r?\n/);
	if (lines.at(-1) === "") lines.pop();
	return { end, lines };
}

const join = ({ end, lines }: Lines) => `${lines.join(end)}${end}`;

/** The section each line belongs to, in lower case; "" before the first one. A [section] line belongs to itself. */
function sections(lines: readonly string[]): string[] {
	let current = "";
	return lines.map((line) => {
		const header = COMMENT.test(line) ? null : SECTION.exec(line);
		if (header) current = (header[1] ?? "").toLowerCase();
		return current;
	});
}

const isHeader = (line: string) => !COMMENT.test(line) && SECTION.test(line);
const isEntry = (line: string) => line.trim() !== "" && !COMMENT.test(line) && !isHeader(line);

/** A line's key and value as the plugin reads them, the value without its comment and quotes. */
function entry(line: string): { key: string; value: string } {
	const bare = line.replace(/[ \t](?:;|\/\/).*$/, "");
	const equals = bare.indexOf("=");
	const value = equals === -1 ? "" : bare.slice(equals + 1).trim();
	return {
		key: equals === -1 ? "" : bare.slice(0, equals).trim(),
		value: value.length >= 2 && value.startsWith('"') && value.endsWith('"') ? value.slice(1, -1) : value,
	};
}

/** Adds a line at the end of a section (or right under its heading with atStart), making the section when the file has none. */
function insert(text: string, section: MapSection, line: string, atStart = false): string {
	const file = split(text);
	const owner = sections(file.lines);
	const header = file.lines.findIndex((candidate, index) => owner[index] === section && isHeader(candidate));
	if (header === -1) {
		if (file.lines.length > 0 && file.lines.at(-1)?.trim() !== "") file.lines.push("");
		file.lines.push(`[${section}]`, line);
		return join(file);
	}
	let at = header + 1;
	if (!atStart) {
		for (let index = header + 1; index < file.lines.length && owner[index] === section; index++) {
			if (isEntry(file.lines[index] as string)) at = index + 1;
		}
	}
	file.lines.splice(at, 0, line);
	return join(file);
}

/** A value that fits on a map file's line; throws when it does not. */
function checkValue(what: string, value: string): string {
	if (value === "" || /[\r\n"]/.test(value) || /(?:^|[ \t])(?:;|\/\/)/.test(value) || value !== value.trim()) {
		throw new Error(`${what} "${value}" cannot be written to a map file: no line break, quote or comment mark, and no space at either end`);
	}
	if (Buffer.byteLength(value, "utf8") > INI_LIMITS.value) {
		throw new Error(`${what} is longer than ${INI_LIMITS.value} characters`);
	}
	return value;
}

/**
 * Lists a mission in [missions]. With first it becomes the mission the map
 * starts with, moved there as its line stands when it was listed already. The text comes back
 * unchanged when nothing has to change.
 */
export function addMission(text: string, mission: string, first = false): string {
	const problem = missionNameProblem(mission);
	if (problem) throw new Error(problem);
	const listed = parseMapFile("map", text).missions;
	if (listed.includes(mission) && (!first || listed[0] === mission)) {
		return text;
	}
	const { lines } = split(text);
	const owner = sections(lines);
	const line = lines.find((candidate, index) => {
		const found = owner[index] === "missions" && isEntry(candidate) ? entry(candidate) : null;
		return found?.key.toLowerCase() === "mission" && found.value === mission;
	});
	const without = line === undefined ? text : removeLines(text, "missions", "mission", mission).text;
	return insert(without, "missions", line ?? `mission = ${mission}`, first);
}

/** A coordinate as a map file holds it: at most two decimals, no exponent. */
function coordinate(value: number): string {
	if (!Number.isFinite(value) || Math.abs(value) > 1e6) {
		throw new Error(`${value} is not a coordinate`);
	}
	return String(Number(value.toFixed(2)));
}

/** Places a robot spawn point in [spawns]. The same point under the same name is not added twice. */
export function addSpawn(text: string, name: string, origin: readonly [number, number, number], yaw = 0): string {
	if (!SAFE_SPAWN.test(name) || name.includes("..") || Buffer.byteLength(name, "utf8") > INI_LIMITS.key) {
		throw new Error(`spawn name "${name}" may only have letters, digits, _, - and ., and at most ${INI_LIMITS.key} characters`);
	}
	const parts = origin.map(coordinate);
	const turn = coordinate(yaw);
	const value = turn === "0" ? parts.join(" ") : `${parts.join(" ")} ${turn}`;
	const same = parseMapFile("map", text).spawns.some(
		(spawn) => spawn.name === name && spawn.origin.every((part, index) => coordinate(part) === parts[index]) && coordinate(spawn.yaw) === turn
	);
	return same ? text : insert(text, "spawns", `${name} = ${value}`);
}

/** Names an entity, by targetname or by class, to take off the map while it loads. */
export function addRemoval(text: string, kind: "name" | "class", value: string): string {
	const wanted = checkValue(kind === "name" ? "targetname" : "classname", value);
	if (kind === "class" && wanted.includes("*")) {
		throw new Error(`class "${wanted}" must be one exact class: AOT removes nothing for a name with *. Add one line for each class`);
	}
	const file = parseMapFile("map", text);
	const have = kind === "name" ? file.removeNames.includes(wanted) : file.removeClasses.includes(wanted.toLowerCase());
	return have ? text : insert(text, "remove", `${kind} = ${wanted}`);
}

/**
 * Takes lines out of a section: those with this key and, when a value is
 * given, this value (compared as the plugin reads it, numbers in a spawn
 * point one by one). Says how many lines went.
 */
export function removeLines(text: string, section: MapSection, key: string, value?: string): { removed: number; text: string } {
	const file = split(text);
	const owner = sections(file.lines);
	const same = (left: string, right: string) => {
		const numbers = (part: string) => part.split(/[ \t]+/).filter(Boolean).map(Number);
		const [a, b] = [numbers(left), numbers(right)];
		const numeric = a.length > 0 && a.length === b.length && [...a, ...b].every(Number.isFinite);
		return numeric ? a.every((part, index) => part === b[index]) : left === right;
	};
	const kept = file.lines.filter((line, index) => {
		if (owner[index] !== section || !isEntry(line)) return true;
		const found = entry(line);
		const keyMatches = section === "spawns" ? found.key === key : found.key.toLowerCase() === key.toLowerCase();
		return !(keyMatches && (value === undefined || same(found.value, value)));
	});
	const removed = file.lines.length - kept.length;
	return { removed, text: removed === 0 ? text : join({ ...file, lines: kept }) };
}
