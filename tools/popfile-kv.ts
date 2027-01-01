// Reading TF2 population files (Valve KeyValues). Keys keep their case; get
// and getAll ignore it, as TF2 does. Used by the mission reader
// (tools/mission-survey.ts) and the site's data (site/scripts/missions.ts).

import { existsSync, readFileSync } from "node:fs";
import { join } from "node:path";

export type Kv = [string, KvValue][];
export type KvValue = string | Kv;

/** A file's tokens: each key, each value, and "{" and "}" (a quoted brace is `{` too; no popfile has one). */
export function tokenize(text: string): string[] {
	const tokens: string[] = [];
	let i = 0;
	while (i < text.length) {
		const c = text[i] as string;
		if (/\s/.test(c)) {
			i += 1;
		} else if (c === "/" && text[i + 1] === "/") {
			while (i < text.length && text[i] !== "\n") {
				i += 1;
			}
		} else if (c === "{" || c === "}") {
			tokens.push(c);
			i += 1;
		} else if (c === '"') {
			let j = i + 1;
			while (j < text.length && text[j] !== '"') {
				j += 1;
			}
			tokens.push(text.slice(i + 1, j));
			i = j + 1;
		} else if (c === "[") {
			// A platform condition such as [$X360]: ignored.
			while (i < text.length && text[i] !== "]") {
				i += 1;
			}
			i += 1;
		} else {
			let j = i;
			while (j < text.length && !/[\s{}"]/.test(text[j] as string)) {
				j += 1;
			}
			tokens.push(text.slice(i, j));
			i = j;
		}
	}
	return tokens;
}

function parseBlock(tokens: string[], start: number): [Kv, number] {
	const out: Kv = [];
	let i = start;
	while (i < tokens.length) {
		const key = tokens[i] as string;
		if (key === "}") {
			return [out, i + 1];
		}
		const next = tokens[i + 1];
		if (next === "{") {
			const [child, end] = parseBlock(tokens, i + 2);
			out.push([key, child]);
			i = end;
		} else {
			out.push([key, next ?? ""]);
			i += 2;
		}
	}
	return [out, i];
}

/**
 * Keys TF2's KeyValues reader trips on: a key whose value is missing, so it
 * takes the next word as the value and then meets a "{" where a key should
 * be, or a "}". TF2 stops reading the file there and loses every wave after
 * it ("KeyValues Error: ... in key"), while parseKv reads on. One line each.
 */
export function keyProblems(text: string): string[] {
	const tokens: { text: string; line: number; quoted: boolean }[] = [];
	text.split(/\r?\n/).forEach((raw, index) => {
		if (/^\s*#base/i.test(raw)) return;
		for (const match of raw.replace(/\/\/.*$/, "").matchAll(/"([^"]*)"|([{}])|\[[^\]]*\]|([^\s{}"]+)/g)) {
			if (match[0].startsWith("[")) continue;
			tokens.push({ line: index + 1, quoted: match[1] !== undefined, text: match[1] ?? match[2] ?? match[3] ?? "" });
		}
	});
	const brace = (i: number, c: string) => tokens[i]?.text === c && !tokens[i]?.quoted;
	const problems: string[] = [];
	let i = 0;
	while (i < tokens.length) {
		if (brace(i, "{") || brace(i, "}")) {
			i += 1;
			continue;
		}
		const key = tokens[i] as (typeof tokens)[number];
		if (brace(i + 1, "{")) {
			i += 2;
			continue;
		}
		if (brace(i + 1, "}") || brace(i + 2, "{")) {
			problems.push(`line ${key.line}: ${key.text} has no value, so TF2 stops reading the file there`);
		}
		i += brace(i + 1, "}") ? 1 : 2;
	}
	return problems;
}

/**
 * A #base name a file may give: a file of the same folder, so no "/" or "\"
 * (either one would reach another folder on some system).
 */
export const isPlainBaseName = (name: string) => !/[\\/]/.test(name);

const everyBaseName = (text: string) => [...text.matchAll(/^\s*#base\s+"?([^"\r\n]+?)"?\s*(?:\/\/.*)?$/gim)].map((match) => (match[1] ?? "").trim());

/**
 * The #base files a population file's text names, as written. A name with a
 * "/" or "\" is left out, so no tool reads or copies a file outside the
 * population folders because a mission names it.
 */
export const popfileBaseNames = (text: string): string[] => everyBaseName(text).filter(isPlainBaseName);

/** The #base names popfileBaseNames leaves out: only to tell the writer, never to read or copy. */
export const popfileBasePaths = (text: string): string[] => everyBaseName(text).filter((name) => !isPlainBaseName(name));

export function parseKv(text: string): { bases: string[]; root: Kv } {
	const bases = popfileBaseNames(text);
	const body = text.replaceAll(/^\s*#base.*$/gim, "");
	return { bases, root: parseBlock(tokenize(body), 0)[0] };
}

export const lower = (s: string) => s.toLowerCase();
export const get = (kv: Kv, key: string) =>
	kv.find(([k]) => lower(k) === lower(key))?.[1];
export const getAll = (kv: Kv, key: string) =>
	kv.filter(([k]) => lower(k) === lower(key)).map(([, v]) => v);
export const str = (v: KvValue | undefined) =>
	typeof v === "string" ? v : undefined;
export const block = (v: KvValue | undefined) =>
	Array.isArray(v) ? v : undefined;
/** Every block a key names inside a block: its Waves, its WaveSpawns. */
export const blocks = (kv: Kv, key: string) =>
	getAll(kv, key).filter((v): v is Kv => Array.isArray(v));

/**
 * Reads a popfile from the first folder that has it, its #base files first,
 * and adds every template it names to `into` (by lower-case name). Throws
 * when a file is in none of them, so a count never rests on a missing
 * template; with `missing`, the file's name goes there instead and the
 * reading goes on without it. Returns the file's WaveSchedule.
 */
export function loadPopfile(
	folders: readonly string[],
	file: string,
	into: Map<string, Kv>,
	missing?: Set<string>,
	seen = new Set<string>()
): { schedule: Kv } {
	// By the name as written, then in lower case, as TF2's own templates are named.
	const path = [file, lower(file)].flatMap((name) => folders.map((dir) => join(dir, name))).find((candidate) => existsSync(candidate));
	if (path === undefined) {
		if (missing) {
			missing.add(file);
			return { schedule: [] };
		}
		throw new Error(`${file} is in none of: ${folders.join(", ")}`);
	}
	seen.add(lower(file));
	const { bases, root } = parseKv(readFileSync(path, "utf8"));
	for (const base of bases) {
		const name = lower(base).endsWith(".pop") ? base : `${base}.pop`;
		// A file that names itself, or two that name each other, is read once.
		if (!seen.has(lower(name))) {
			loadPopfile(folders, name, into, missing, seen);
		}
	}
	// TF2 reads the file's first block whatever its name.
	const schedule =
		block(get(root, "WaveSchedule")) ??
		root.map(([, value]) => block(value)).find(Boolean) ??
		root;
	for (const [name, body] of block(get(schedule, "Templates")) ?? []) {
		if (Array.isArray(body)) {
			into.set(lower(name), body);
		}
	}
	return { schedule };
}
