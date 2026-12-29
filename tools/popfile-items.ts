// The items a population file gives its robots or changes, and whether TF2 has
// them. TF2 looks an item up by its exact name (capitals do not matter) in
// scripts/items/items_game.txt: with another name the robot goes without the
// hat or weapon, or the weapon keeps its normal strength. No error is shown.
//
// CI has no TF2, so the items AOT's missions name are listed in
// tools/tf2-items.txt. A name that is not on the list is either wrong or new;
// this looks it up in TF2's own file and writes the list again (it says which
// names TF2 does not have):
//
//   bun tools/popfile-items.ts --tf <tf folder of a server or a game>

import { readdirSync, readFileSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";

import { repoRoot } from "./aot-files";
import { block, get, type Kv, lower, parseKv, str } from "./popfile-kv";

const LIST = join(repoRoot, "tools/tf2-items.txt");
const POPULATION = join(repoRoot, "scripts/population");

/** Every block with its key, at any depth. */
function* blocks(kv: Kv): Generator<[string, Kv]> {
	for (const [key, value] of kv) {
		const child = block(value);
		if (child) {
			yield [lower(key), child];
			yield* blocks(child);
		}
	}
}

/** Every item a population file's text gives a robot (Item) or changes (ItemName), in lower case. */
export function itemsNamed(text: string): string[] {
	const names = new Set<string>();
	for (const [, child] of blocks(parseKv(text).root)) {
		for (const [key, value] of child) {
			const name = str(value);
			if (name !== undefined && (lower(key) === "item" || lower(key) === "itemname")) {
				names.add(lower(name));
			}
		}
	}
	return [...names].sort();
}

/** How many ItemAttributes blocks do not say which item they change: TF2 skips those. */
export const namelessChanges = (text: string): number =>
	[...blocks(parseKv(text).root)].filter(([key, child]) => key === "itemattributes" && !str(get(child, "ItemName"))).length;

let known: Set<string> | null = null;

/** The items of TF2 on the list. */
export function knownItems(): Set<string> {
	known ??= new Set(readFileSync(LIST, "utf8").split(/\r?\n/).filter((line) => line !== "" && !line.startsWith("#")));
	return known;
}

/** Every item AOT's missions name, with the missions that name it. */
export function itemsOfMissions(folder: string = POPULATION): Map<string, string[]> {
	const found = new Map<string, string[]>();
	for (const file of readdirSync(folder).filter((name) => /\.pop$/i.test(name)).sort()) {
		for (const name of itemsNamed(readFileSync(join(folder, file), "utf8"))) {
			found.set(name, [...(found.get(name) ?? []), file]);
		}
	}
	return found;
}

/** The names of the items in the text of TF2's items_game.txt, in lower case. */
export function itemsOfGame(text: string): Set<string> {
	const game = block(parseKv(text).root[0]?.[1]) ?? [];
	const names = game
		.filter(([key]) => lower(key) === "items")
		.flatMap(([, items]) => (block(items) ?? []).map(([, item]) => str(get(block(item) ?? [], "name"))));
	return new Set(names.filter((name) => name !== undefined).map(lower));
}

function main(argv: readonly string[]) {
	if (argv[0] !== "--tf" || !argv[1]) {
		throw new Error("usage: bun tools/popfile-items.ts --tf <tf folder>");
	}
	const game = itemsOfGame(readFileSync(join(resolve(argv[1]), "scripts/items/items_game.txt"), "utf8"));
	const names = [...itemsOfMissions()].sort(([a], [b]) => (a < b ? -1 : 1));
	for (const [name, missions] of names.filter(([entry]) => !game.has(entry))) {
		console.log(`TF2 does not have ${name} (${missions.join(", ")})`);
		process.exitCode = 1;
	}
	const list = names.map(([name]) => name).filter((name) => game.has(name));
	writeFileSync(LIST, `# Items of TF2 that AOT's missions name. Written by tools/popfile-items.ts.\n${list.join("\n")}\n`);
	console.log(`${list.length} items of TF2 written to tools/tf2-items.txt`);
}

if (import.meta.main) {
	main(process.argv.slice(2));
}
