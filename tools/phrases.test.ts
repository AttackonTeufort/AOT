// What players read, in every language: no phrase is missing, each takes the
// same values as the English one, and filled in with the longest values it
// fits its message. Limits are in bytes: a Russian letter has two, a Chinese
// or Korean one three.
//
//   bun test tools

import { describe, expect, test } from "bun:test";

import { readCatalogue } from "./mission-list";
import { phraseLanguages } from "./phrase-files";
import {
	callArguments,
	directTexts,
	englishOf,
	fillPhrase,
	parsePhrases,
	pluginSource,
	readPhrases,
	shownPhrases,
	valuesOf,
	withoutComments,
} from "./phrases";

const bytes = (text: string) => new TextEncoder().encode(text).length;

/** Those of titan's players and TF2's own (Latvian has no TF2, so it reads English). */
const LANGUAGES = ["chi", "de", "es", "fi", "fr", "hu", "ko", "nl", "no", "pl", "pt", "ru", "tr"];

// The longest values. A player's name is cut to 48 bytes (AOT_SHOWN_NAME), a
// mission's label to 79 (AOT_MISSION_LABEL).
const NAME = "N".repeat(48);
const LABEL = "L".repeat(79);
const MAP = "m".repeat(64);
const NUMBER = "99999999";
/** The texts each phrase with a %s takes; one not in here fails the check. */
const TEXTS: Record<string, string[]> = {
	"%s asks for all humans to play %s: vote in the menu.": [NAME, "BLU"],
	"%s asks to switch the mission to %s: vote in the menu.": [NAME, LABEL],
	"%s could not be loaded; the mission stays. The server's error log says why.": [LABEL],
	"%s is already running.": [LABEL],
	"%s is infected! Humans left: %d": [NAME],
	"%s is not a mission this map can run. Type !missions for the list.": [LABEL],
	"%s killed the robots' Hale boss! Its minions fall with it.": [NAME],
	"%s switched the humans to %s.": [NAME, "BLU"],
	"%s switched the mission to %s.": [NAME, LABEL],
	"%s works on Mann vs. Machine maps only.": ["!side"],
	"A Tank is coming! Health: %d of %d. Players: %d. Server: %s": ["x1000.0"],
	"All humans play %s here.": ["BLU"],
	"All humans switch to %s?": ["BLU"],
	"Humans play %s now. The mission goes on at wave %d, with your credits and upgrades.": ["BLU"],
	"Humans switch to %s: the map loads again in 5 seconds, and the mission starts from wave 1.": ["BLU"],
	"Missions on %s": [MAP],
	"Objective complete! %s wins the last wave and the mission.": ["BLU"],
	"Objective complete! %s wins wave %d. Get ready for wave %d.": ["BLU"],
	"Running: %s": [LABEL],
	"Survive: %s": ["9999:59"],
	"Switch the mission to %s?": [LABEL],
	"The Tank's health changes: %d of %d. Players: %d. Server: %s": ["x1000.0"],
	"The humans switch to %s when this wave ends.": ["BLU"],
	"The mission is now %s.": [LABEL],
	"Type !side to vote for all humans to play %s.": ["BLU"],
	"Wave %d: BLU has %s to complete the objective, or destroy every robot.": ["9999:59"],
	"Zombie Infection: survive for %s, or destroy every robot.": ["9999:59"],
};

const sources = pluginSource();
const shown = shownPhrases(sources);
const english = readPhrases("en");
const files = new Map([["en", english], ...LANGUAGES.map((language) => [language, readPhrases(language)] as const)]);

/** The phrase in a language, with the values given or the longest ones. */
function read(language: string, name: string, given?: string[]): string {
	const text = files.get(language)?.get(name)?.get(language) ?? "";
	const texts = [...(TEXTS[name] ?? [])];
	return fillPhrase(text, given ?? valuesOf(name).map((kind) => (kind === "s" ? (texts.shift() ?? "?") : NUMBER)));
}

describe("reading the source and the files", () => {
	test("splits a call's values, with commas and brackets in texts", () => {
		expect(callArguments('AotChat(client, "a, (b)", f(1, 2), \')\');', 7)).toEqual(["client", '"a, (b)"', "f(1, 2)", "')'"]);
	});

	test("leaves comments out, not a // in a text", () => {
		expect(withoutComments('a("http://x"); // AotChat(\n/* b */c')).toBe('a("http://x"); \nc');
	});

	test("finds a phrase that is there twice", () => {
		expect(() => parsePhrases('"Phrases"\n{\n\t"A"\n\t{\n\t}\n\t"A"\n\t{\n\t}\n}')).toThrow("twice");
	});

	test("finds a text written past the phrases", () => {
		const text = 'PrintToChat(client, "\\x04Hello %N", client);\nPrintHintText(client, "%s", hint);';
		expect(directTexts([{ path: "x.inc", text }])).toHaveLength(1);
		expect(directTexts([{ path: "x.inc", text: 'ShowSyncHudText(client, hud, "$%d", 5);' }])).toEqual([]);
	});

	test("fills in values in any order", () => {
		expect(fillPhrase("{2} of {1}, 5%%", ["7", "3"])).toBe("3 of 7, 5%");
	});
});

describe("the source", () => {
	test("shows players no text past texts.inc", () => {
		expect(directTexts(sources)).toEqual([]);
	});

	test("shows only phrases the English file has, with their values", () => {
		expect(shown.length).toBeGreaterThan(100);
		expect(shown.filter((entry) => !english.has(entry.phrase)).map((entry) => `${entry.where}: ${entry.phrase}`)).toEqual([]);
		expect(shown.filter((entry) => valuesOf(entry.phrase).length !== entry.values).map((entry) => `${entry.where}: ${entry.phrase}`)).toEqual([]);
	});

	test("shows every phrase of the English file", () => {
		const used = new Set(shown.map((entry) => entry.phrase));
		expect([...english.keys()].filter((name) => !used.has(name))).toEqual([]);
	});

	test("has the longest texts of every %s in this check", () => {
		const wrong = [...english.keys()].filter((name) => valuesOf(name).filter((kind) => kind === "s").length !== (TEXTS[name] ?? []).length);
		expect(wrong).toEqual([]);
	});
});

describe("the phrase files", () => {
	test("are there for every language", () => {
		expect(phraseLanguages()).toEqual(LANGUAGES);
	});

	test("have the English text of the source", () => {
		for (const [name, entry] of english) {
			const { en, format } = englishOf(name);
			expect(entry.get("en")).toBe(en);
			expect(entry.get("#format") ?? "").toBe(format);
			expect(name.replaceAll("%%", "")).not.toMatch(/%[^ds]/);
		}
	});

	for (const language of LANGUAGES) {
		test(`${language}: has every phrase, with the English one's values`, () => {
			const phrases = files.get(language) as Map<string, Map<string, string>>;
			expect([...phrases.keys()].sort()).toEqual([...english.keys()].sort());
			const values = (text: string) => (text.match(/\{\d+\}|%%/g) ?? []).sort().join(" ");
			const wrong: string[] = [];
			for (const [name, entry] of phrases) {
				const text = entry.get(language) ?? "";
				const single = text.replaceAll("%%", "").includes("%");
				if (text.trim() !== text || text === "" || entry.size !== 1 || single || /[\\\u0000-\u001f\ufffd]/.test(text)) wrong.push(`${name}: ${text}`);
				if (values(text) !== values(englishOf(name).en)) wrong.push(`${name}: ${text}`);
			}
			expect(wrong).toEqual([]);
		});
	}
});

describe("the length", () => {
	for (const language of ["en", ...LANGUAGES]) {
		test(`${language}: every phrase fits its chat line or its buffer`, () => {
			const long = shown
				.filter((entry) => bytes(read(language, entry.phrase)) > entry.room)
				.map((entry) => `${entry.where}: ${bytes(read(language, entry.phrase))} bytes for ${entry.room}: ${read(language, entry.phrase)}`);
			expect(long).toEqual([]);
		});

		test(`${language}: hints have 127 characters`, () => {
			const hints = [
				read(language, "BLU's spawn opens when the wave starts."),
				read(language, "The robots are coming for you!"),
				`${read(language, "This point is locked.")}\n \n${read(language, "Robots to destroy before it opens: %d", ["9999"])}`,
			];
			for (const hint of hints) expect([...hint].length).toBeLessThanOrEqual(127);
		});

		// A menu page is one message of 512 bytes; SourceMod cuts the rest.
		test(`${language}: the longest menu pages fit 512 bytes`, () => {
			const page = (title: string[], items: string[]) => bytes([`${title.join("\n \n")}\n `, ...items.map((item, index) => `${index + 1}. ${item}`)].join("\n"));
			// Back, Next and Exit as SourceMod writes them, in its longest language.
			const keys = ["Предыдущая", "Следующая", "Выход"];
			const missions = readCatalogue() ?? [];
			expect(missions.length).toBeGreaterThan(100);
			const longest = (tier?: string) =>
				[...new Set(missions.filter((mission) => tier === undefined || mission.tier === tier).map((mission) => mission.label))]
					.sort((a, b) => bytes(b) - bytes(a))
					.slice(0, 7);
			// The longest name of a map AOT has a file for has 20 bytes.
			const map = read(language, "Missions on %s", ["m".repeat(24)]);
			const running = `${longest()[0]} [Tanks]`;
			const waves = read(language, "waves: %d", ["10"]);
			const tierNames = ["Normal", "Intermediate", "Advanced", "Expert", "Other"].map((tier) => read(language, tier));

			expect(page([map, read(language, "Running: %s", [running])], [...tierNames.map((tier) => `${tier} (150)`), "666 (150)", ...keys])).toBeLessThanOrEqual(511);
			const widest = tierNames.toSorted((a, b) => bytes(b) - bytes(a))[0] as string;
			for (const tier of new Set(missions.map((mission) => mission.tier))) {
				const items = longest(tier).map((label) => `${label} (${waves})`);
				items[0] += `, ${read(language, "running")}`;
				expect(page([map, widest], [...items, ...keys])).toBeLessThanOrEqual(511);
			}
			const answers = [read(language, "Yes"), read(language, "No")];
			expect(page([read(language, "Switch the mission to %s?"), read(language, "It starts at wave 1.")], answers)).toBeLessThanOrEqual(391);
			for (const job of ["You attack.", "You defend."]) {
				for (const cost of ["The wave, your credits and your upgrades stay.", "The map loads again, and the mission starts from wave 1."]) {
					expect(page(["All humans switch to %s?", job, cost].map((name) => read(language, name)), answers)).toBeLessThanOrEqual(399);
				}
			}
		});
	}
});
