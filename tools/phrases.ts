// Reads what players read: the phrase files in addons/sourcemod/translations
// and the places in the source that show a phrase (scripting/aot/texts.inc).
// tools/phrases.test.ts holds them to each other and to TF2's limits.

import { readdirSync, readFileSync } from "node:fs";
import { join, resolve } from "node:path";

import { PHRASE_DIR, PHRASE_FILE } from "./phrase-files";

const root = resolve(import.meta.dirname, "..");

/** A phrase file: each phrase's entries ("en", "#format", ...), by the phrase's name. */
export type Phrases = Map<string, Map<string, string>>;

/** Reads a phrase file; throws on a line it does not know and on a phrase that is there twice. */
export function parsePhrases(text: string): Phrases {
	const phrases: Phrases = new Map();
	let depth = 0;
	let name = "";
	for (const [index, raw] of text.split(/\r?\n/).entries()) {
		const line = raw.trim();
		const fault = (what: string) => new Error(`line ${index + 1}: ${what}: ${line}`);
		if (line === "" || line.startsWith("//")) continue;
		if (line === "{") {
			depth++;
			continue;
		}
		if (line === "}") {
			depth--;
			continue;
		}
		const words = [...line.matchAll(/"([^"]*)"/g)].map((match) => match[1] as string);
		if (line.replace(/"[^"]*"/g, "").trim() !== "") throw fault("not a phrase line");
		if (depth === 0 && words.length === 1 && words[0] === "Phrases") continue;
		if (depth === 1 && words.length === 1) {
			name = words[0] as string;
			if (phrases.has(name)) throw fault("twice");
			phrases.set(name, new Map());
			continue;
		}
		const entry = phrases.get(name);
		if (depth !== 2 || words.length !== 2 || !entry) throw fault("not a phrase line");
		if (entry.has(words[0] as string)) throw fault("twice");
		entry.set(words[0] as string, words[1] as string);
	}
	if (depth !== 0) throw new Error("a { or } is missing");
	return phrases;
}

/** The phrases of a language ("en" for the file with the names). */
export function readPhrases(language: string): Phrases {
	const folder = language === "en" ? PHRASE_DIR : `${PHRASE_DIR}/${language}`;
	return parsePhrases(readFileSync(join(root, folder, PHRASE_FILE), "utf8"));
}

/** The values a phrase's name takes, in order: "d" or "s". */
export const valuesOf = (name: string) => [...name.replaceAll("%%", "").matchAll(/%(.)/g)].map((match) => match[1] as string);

/** What "en" and "#format" have to be for a phrase's name. */
export function englishOf(name: string): { en: string; format: string } {
	let count = 0;
	const en = name.replace(/%([%ds])/g, (word) => (word === "%%" ? word : `{${++count}}`));
	return { en, format: valuesOf(name).map((kind, index) => `{${index + 1}:${kind}}`).join(",") };
}

/** A phrase with its values, as the player reads it. */
export const fillPhrase = (text: string, values: readonly string[]) =>
	text.replace(/\{(\d+)\}/g, (_, index: string) => values[Number(index) - 1] ?? "?").replaceAll("%%", "%");

// ---- The source ---------------------------------------------------------------

/** One place that shows a phrase. */
export type Shown = {
	where: string;
	phrase: string;
	/** The values passed with it. */
	values: number;
	/** The bytes that fit: the chat line's, or those of the buffer it is written to. */
	room: number;
};

export type Source = { path: string; text: string };

const SCRIPTING = "addons/sourcemod/scripting";
export const TEXTS_FILE = `${SCRIPTING}/aot/texts.inc`;

/** The plugin's source, without its comments. */
export function pluginSource(): Source[] {
	const paths = [
		`${SCRIPTING}/aot.sp`,
		...readdirSync(join(root, SCRIPTING, "aot"))
			.filter((name) => name.endsWith(".inc"))
			.sort()
			.map((name) => `${SCRIPTING}/aot/${name}`),
	];
	return paths.map((path) => ({ path, text: withoutComments(readFileSync(join(root, path), "utf8")) }));
}

/** SourcePawn with its comments blanked and its lines kept. */
export function withoutComments(text: string): string {
	return text.replace(/"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])+'|\/\/[^\n]*|\/\*[\s\S]*?\*\//g, (part) =>
		part.startsWith("/") ? part.replace(/[^\n]/g, "") : part,
	);
}

/** The arguments of the call whose "(" is at open. */
export function callArguments(text: string, open: number): string[] {
	const found: string[] = [];
	let depth = 0;
	let from = open + 1;
	for (let at = open; at < text.length; at++) {
		const letter = text[at] as string;
		if (letter === '"' || letter === "'") {
			for (at++; at < text.length && text[at] !== letter; at++) if (text[at] === "\\") at++;
		} else if (letter === "(" || letter === "[" || letter === "{") {
			depth++;
		} else if (letter === ")" || letter === "]" || letter === "}") {
			depth--;
			if (depth === 0) {
				found.push(text.slice(from, at).trim());
				return found.filter((part, index) => part !== "" || index > 0);
			}
		} else if (letter === "," && depth === 1) {
			found.push(text.slice(from, at).trim());
			from = at + 1;
		}
	}
	throw new Error("a call without its end");
}

export const lineOf = (text: string, at: number) => text.slice(0, at).split("\n").length;

/** The text of a string in the source, or null for anything else. */
export function literal(argument: string): string | null {
	const match = /^"((?:\\.|[^"\\])*)"$/.exec(argument);
	return match ? (match[1] as string).replaceAll('\\"', '"') : null;
}

/** Every call of the named functions. */
export function calls(source: Source, names: readonly string[]) {
	const found: { args: string[]; at: number; name: string; where: string }[] = [];
	for (const match of source.text.matchAll(new RegExp(`(?<![\\w])(${names.join("|")})\\(`, "g"))) {
		const before = source.text.slice(source.text.lastIndexOf("\n", match.index) + 1, match.index);
		// "void AotChat(int client, ..." is the function itself.
		if (/^(static |stock )?(void|bool|int|Action) $/.test(before)) continue;
		found.push({
			args: callArguments(source.text, match.index + match[0].length - 1),
			at: match.index,
			name: match[1] as string,
			where: `${source.path}:${lineOf(source.text, match.index)}`,
		});
	}
	return found;
}

/** Where each function takes the phrase. */
const PHRASE_AT: Record<string, number> = { AotChat: 1, AotChatAll: 0, AotReply: 1, AotText: 3, MoveAotHumanToRed: 1 };

/** A number, or what #define gives a name, sums included. */
function sizeOf(expression: string, sources: readonly Source[]): number {
	return expression.split("+").reduce((sum, part) => {
		const word = part.trim();
		if (/^\d+$/.test(word)) return sum + Number(word);
		for (const source of sources) {
			const value = new RegExp(`^#define ${word}[ \\t]+(\\d+)`, "m").exec(source.text)?.[1];
			if (value) return sum + Number(value);
		}
		throw new Error(`no size for ${word}`);
	}, 0);
}

/**
 * Every phrase the source shows. A text that is not written in the call comes
 * from one of two places: a mission's tier (g_AotTierNames) or teams_keep.inc's
 * reason (why); any other one throws.
 */
export function shownPhrases(sources: readonly Source[]): Shown[] {
	const shown: Shown[] = [];
	const chatRoom = sizeOf("AOT_CHAT_TEXT", sources) - 1;
	const tiers = sources
		.map((source) => /g_AotTierNames\[\]\[\] = \{([^}]*)\}/.exec(source.text)?.[1])
		.find((list) => list !== undefined);
	if (!tiers) throw new Error("no g_AotTierNames");
	for (const source of sources) {
		for (const call of calls(source, Object.keys(PHRASE_AT))) {
			const at = PHRASE_AT[call.name] as number;
			const argument = call.args[at] as string;
			const values = call.name === "MoveAotHumanToRed" ? 0 : call.args.length - at - 1;
			let room = chatRoom;
			if (call.name === "AotText") {
				if (call.args[2] !== `sizeof(${call.args[1]})`) {
					if (argument !== "tier") throw new Error(`${call.where}: AotText needs the buffer's sizeof`);
					room = 63;
				} else {
					const declared = [...source.text.slice(0, call.at).matchAll(new RegExp(`char ${call.args[1]}\\[([^\\]]+)\\]`, "g"))].at(-1)?.[1];
					if (!declared) throw new Error(`${call.where}: no buffer ${call.args[1]}`);
					room = sizeOf(declared, sources) - 1;
				}
			}
			const text = literal(argument);
			if (text === "") continue;
			if (text !== null) {
				shown.push({ phrase: text, room, values, where: call.where });
			} else if (argument === "tier") {
				// "666" reads the same everywhere.
				for (const tier of [...tiers.matchAll(/"([^"]+)"/g)].map((match) => match[1] as string)) {
					if (tier !== "666") shown.push({ phrase: tier, room, values, where: call.where });
				}
			} else if (argument === "why") {
				// teams.inc passes on what MoveAotHumanToRed was given.
				if (call.name === "AotChat") continue;
				for (const copy of calls(source, ["strcopy"])) {
					const reason = copy.args[0] === "why" ? literal(copy.args[2] as string) : null;
					if (!reason) continue;
					// The buffer holds the phrase's name; the player reads it in chat.
					const declared = [...source.text.slice(0, copy.at).matchAll(/char why\[([^\]]+)\]/g)].at(-1)?.[1];
					if (!declared || reason.length >= sizeOf(declared, sources)) throw new Error(`${copy.where}: the text is longer than its buffer`);
					shown.push({ phrase: reason, room, values, where: copy.where });
				}
			} else {
				throw new Error(`${call.where}: ${argument} is not a text the check can read`);
			}
		}
	}
	return shown;
}

/** The functions that show a text as it is, in one language. */
const DIRECT = [
	"PrintToChat",
	"PrintToChatAll",
	"PrintHintText",
	"PrintHintTextToAll",
	"PrintCenterText",
	"PrintCenterTextAll",
	"ShowHudText",
	"ShowSyncHudText",
	"SetTitle",
	"AddItem",
];

/**
 * Texts with words in them that go to players past texts.inc. A vote's "Yes"
 * and "No" are drawn in each player's language later (DrawAotYesNo).
 */
export function directTexts(sources: readonly Source[]): string[] {
	const found: string[] = [];
	for (const source of sources.filter((entry) => entry.path !== TEXTS_FILE)) {
		for (const call of calls(source, DIRECT)) {
			// AddItem's first text is the choice's own name, which nobody reads.
			const args = call.name === "AddItem" ? call.args.slice(1) : call.args;
			for (const [, text] of args.join(",").matchAll(/"((?:\\.|[^"\\])*)"/g)) {
				const words = (text as string).replace(/%[-.\d]*[a-zA-Z]/g, "").replace(/\\(x[0-9a-fA-F]{2}|.)/g, "");
				if (/\p{L}/u.test(words) && !(call.name === "AddItem" && (words === "Yes" || words === "No"))) {
					found.push(`${call.where}: ${text}`);
				}
			}
		}
	}
	return found;
}
