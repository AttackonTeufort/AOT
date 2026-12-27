// Where the plugin's texts are: addons/sourcemod/translations/aot.phrases.txt
// in English and one folder for each other language. tools/aot-files.ts puts
// them in the release; tools/phrases.ts reads them.

import { existsSync, readdirSync } from "node:fs";
import { join, resolve } from "node:path";

const root = resolve(import.meta.dirname, "..");

/** The folder and the file name of the phrases, under tf/ and under the repo. */
export const PHRASE_DIR = "addons/sourcemod/translations";
export const PHRASE_FILE = "aot.phrases.txt";

/** The languages next to English: a folder each, named as SourceMod's languages.cfg does. */
export function phraseLanguages(): string[] {
	return readdirSync(join(root, PHRASE_DIR), { withFileTypes: true })
		.filter((entry) => entry.isDirectory() && existsSync(join(root, PHRASE_DIR, entry.name, PHRASE_FILE)))
		.map((entry) => entry.name)
		.sort();
}

/** Every phrase file, as paths under tf/. */
export function phraseFiles(): string[] {
	return [`${PHRASE_DIR}/${PHRASE_FILE}`, ...phraseLanguages().map((language) => `${PHRASE_DIR}/${language}/${PHRASE_FILE}`)];
}
