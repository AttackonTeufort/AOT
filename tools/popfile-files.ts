// The models, materials and sounds a population file names, and whether TF2
// has them: a robot that shoots a model TF2 does not have shoots an ERROR sign.
//
// CI has no TF2, so the files of TF2 that AOT's missions name are listed in
// tools/tf2-files.txt. A name that is not on the list is either wrong or new;
// this looks it up in TF2's own packages and in its loose files, and writes
// the list again (it says which names TF2 does not have):
//
//   bun tools/popfile-files.ts --tf <tf folder of a server or a game>

import { existsSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";

import { repoRoot } from "./aot-files";
import { readVpk } from "./vpk";

const LIST = join(repoRoot, "tools/tf2-files.txt");
const POPULATION = join(repoRoot, "scripts/population");

/** Every model, material and sound a population file's text names: lower case, with /, under TF2's tf/ folder. */
export function filesNamed(text: string): string[] {
	const names = new Set<string>();
	for (const line of text.split(/\r?\n/)) {
		const code = line.replace(/(^|\s)\/\/.*$/, "");
		for (const [match] of code.matchAll(/[\w./\\-]+\.(?:mdl|vmt|wav|mp3)\b/gi)) {
			const name = match.toLowerCase().replaceAll(/[\\/]+/g, "/").replace(/^\//, "");
			if (/\.(?:wav|mp3)$/.test(name)) {
				names.add(name.startsWith("sound/") ? name : `sound/${name}`);
			} else {
				names.add(name.endsWith(".vmt") && !name.startsWith("materials/") ? `materials/${name}` : name);
			}
		}
	}
	return [...names].sort();
}

let known: Set<string> | null = null;

/** The files of TF2 on the list. */
export function knownFiles(): Set<string> {
	known ??= new Set(readFileSync(LIST, "utf8").split(/\r?\n/).filter((line) => line !== "" && !line.startsWith("#")));
	return known;
}

/** The files a population file's text names that are not on the list. */
export const missingFiles = (text: string, files: ReadonlySet<string> = knownFiles()): string[] => filesNamed(text).filter((name) => !files.has(name));

/** Every file AOT's missions name, with the missions that name it. */
export function filesOfMissions(folder: string = POPULATION): Map<string, string[]> {
	const found = new Map<string, string[]>();
	for (const file of readdirSync(folder).filter((name) => /\.pop$/i.test(name)).sort()) {
		for (const name of filesNamed(readFileSync(join(folder, file), "utf8"))) {
			found.set(name, [...(found.get(name) ?? []), file]);
		}
	}
	return found;
}

function main(argv: readonly string[]) {
	if (argv[0] !== "--tf" || !argv[1]) {
		throw new Error("usage: bun tools/popfile-files.ts --tf <tf folder>");
	}
	const tf = resolve(argv[1]);
	const packages = readdirSync(tf).filter((name) => /_dir\.vpk$/i.test(name)).map((name) => readVpk(join(tf, name)).entries);
	if (packages.length === 0) {
		throw new Error(`${tf} has no _dir.vpk: it is not TF2's tf folder`);
	}
	const has = (name: string) => packages.some((entries) => entries.has(name)) || existsSync(join(tf, name));
	const names = [...filesOfMissions()].sort(([a], [b]) => (a < b ? -1 : 1));
	for (const [name, missions] of names.filter(([entry]) => !has(entry))) {
		console.log(`TF2 does not have ${name} (${missions.join(", ")})`);
		process.exitCode = 1;
	}
	const list = names.map(([name]) => name).filter(has);
	writeFileSync(LIST, `# Files of TF2 that AOT's missions name. Written by tools/popfile-files.ts.\n${list.join("\n")}\n`);
	console.log(`${list.length} files of TF2 written to tools/tf2-files.txt`);
}

if (import.meta.main) {
	main(process.argv.slice(2));
}
