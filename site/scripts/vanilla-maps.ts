// Writes src/data/vanilla-maps.json and public/maps/<map>.webp: every map
// built into TF2, with its name, game modes, date added and picture, for the
// landing page's "Next stops" board (src/lib/vanilla-maps.ts).
//
//   bun run maps:vanilla [--server <tf/maps folder>] [--refresh]
//
// The list is the Team Fortress Wiki's "List of maps" page (its "Maps"
// table), read through the MediaWiki API. Mann vs. Machine maps (AOT is Mann
// vs. Machine already), training maps, itemtest and the background maps are
// left out.
//
// --server checks the list against the maps a stock TF2 server ships (its
// tf/maps folder of .bsp files): it prints the maps in one and not the other,
// and adds a shipped map the list lacks, from the page's "Developer maps"
// table or else from a wiki search. Without --server, the maps an earlier run
// added that way are kept.
//
// Each picture is fetched once (the wiki thumbnail 960 pixels wide) and saved
// as WebP; a run keeps the pictures already saved unless the wiki's file for
// the map changed, or --refresh is given. The maps behind the "ways to lose a
// wave" cards also get a 1600 pixel copy in public/maps/large. Requests go one
// at a time with a pause (scripts/wiki-api.ts).

import { existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

import { LOSE_MAPS } from "../src/components/aot-site/aot-war-facts";
import type { VanillaMap } from "../src/lib/vanilla-maps";
import { LARGE_WIDTH, removeStalePictures, savePicture } from "./map-pictures";
import { findMapPage, findMapPicture, pageHtml } from "./wiki-api";
import { readMapTable, WIKI, type WikiMapRow } from "./wiki-map-table";

const here = dirname(fileURLToPath(import.meta.url));
const OUT = join(here, "..", "src/data/vanilla-maps.json");
const PICTURES = join(here, "..", "public/maps");
/** Large copies, for the maps shown edge to edge on a big card. */
const LARGE_PICTURES = join(PICTURES, "large");
const LARGE = new Set(Object.values(LOSE_MAPS));

/** Maps that are not played as a match: AOT leaves them alone. */
const SKIP = [/^mvm_/, /^tr_/, /^itemtest$/, /^background\d*$/];
const playable = (map: string) => !SKIP.some((pattern) => pattern.test(map));

function readArgs(argv: readonly string[]) {
	const options: { refresh: boolean; server: string | null } = { refresh: false, server: null };
	for (let index = 0; index < argv.length; index++) {
		const name = argv[index];
		if (name === "--refresh") {
			options.refresh = true;
		} else if (name === "--server" && argv[index + 1] !== undefined) {
			options.server = resolve(argv[++index] as string);
		} else {
			throw new Error(`unknown option ${name}; use --server <tf/maps folder> or --refresh`);
		}
	}
	return options;
}

/** Version tails map makers add: _rc6, _b18, _final1, _v4, _a2. */
const VERSION = /^(rc\d*\w*|b\d+\w*|final\d*|v\d+\w*|a\d+\w*)$/;

/** A name from a file name, for a map the wiki has no name for:
 * "cp_snakewater_final1" reads "Snakewater". */
function nameFromFile(map: string): string {
	const [, ...words] = map.split("_");
	const kept = words.filter((word) => !VERSION.test(word));
	return (kept.length ? kept : words)
		.map((word) => word.charAt(0).toUpperCase() + word.slice(1))
		.join(" ");
}

/** "Badlands (Control Point)" shows as "Badlands": the board names the mode. */
const plainName = (title: string) => title.replace(/\s*\([^)]*\)$/, "") || title;

function readPrevious(): VanillaMap[] {
	return existsSync(OUT) ? (JSON.parse(readFileSync(OUT, "utf8")) as VanillaMap[]) : [];
}

/** The .bsp maps in a server's tf/maps folder. */
function shippedMaps(folder: string): string[] {
	return readdirSync(folder)
		.filter((file) => file.toLowerCase().endsWith(".bsp"))
		.map((file) => file.slice(0, -".bsp".length))
		.sort();
}

/** Prints the maps the server ships that the list lacks, and the other way round. */
function reportServer(shipped: readonly string[], listed: ReadonlySet<string>) {
	const onServer = new Set(shipped);
	const notListed = shipped.filter((map) => !listed.has(map));
	const notShipped = [...listed].filter((map) => !onServer.has(map)).sort();
	console.log(`server: ${shipped.length} maps; list of maps: ${listed.size}`);
	console.log(`on the server, not in the list: ${notListed.join(", ") || "none"}`);
	console.log(`in the list, not on the server: ${notShipped.join(", ") || "none"}`);
}

/** A shipped map the list lacks: its Developer maps row, or what a search finds. */
async function findUnlisted(map: string, developer: readonly WikiMapRow[]): Promise<WikiMapRow> {
	const row = developer.find((entry) => entry.map === map);
	if (row) {
		return row;
	}
	const title = await findMapPage(map);
	const page = title === null ? null : `/wiki/${encodeURIComponent(title.replaceAll(" ", "_"))}`;
	return {
		added: null,
		community: false,
		map,
		modes: [],
		page: page ?? `/w/index.php?search=${encodeURIComponent(map)}`,
		picture: await findMapPicture(map, title),
		title: nameFromFile(map),
	};
}

async function toEntry(
	row: WikiMapRow,
	listed: boolean,
	previous: VanillaMap | undefined,
	refresh: boolean
): Promise<VanillaMap> {
	const fileUrl = row.picture ? `${WIKI}/wiki/File:${row.picture.file}` : null;
	const changed = previous?.fileUrl !== fileUrl;
	const saved = row.picture ? await savePicture(PICTURES, row.map, row.picture, refresh || changed) : null;
	if (row.picture && !saved) {
		console.warn(`${row.map}: ${row.picture.file} is gone from the wiki`);
	}
	if (row.picture && saved && LARGE.has(row.map)) {
		await savePicture(LARGE_PICTURES, row.map, row.picture, refresh || changed, {
			site: "/maps/large",
			width: LARGE_WIDTH,
		});
	}
	return {
		added: row.added,
		community: row.community,
		fileUrl: saved ? fileUrl : null,
		image: saved?.image ?? null,
		imageHeight: saved?.height ?? null,
		imageWidth: saved?.width ?? null,
		listed,
		map: row.map,
		modes: row.modes,
		name: plainName(row.title),
		prefix: row.map.split("_")[0] ?? row.map,
		wikiUrl: `${WIKI}${row.page}`,
	};
}

async function main() {
	const options = readArgs(process.argv.slice(2));
	const previous = readPrevious();
	const html = await pageHtml("List_of_maps");
	const table = readMapTable(html, "Maps");
	const developer = readMapTable(html, "Developer_maps");
	const listed = new Set(table.map((row) => row.map));

	let unlisted: string[];
	if (options.server) {
		const shipped = shippedMaps(options.server);
		reportServer(shipped, listed);
		unlisted = shipped.filter((map) => !listed.has(map) && playable(map));
	} else {
		unlisted = previous.filter((map) => !map.listed && !listed.has(map.map)).map((map) => map.map);
	}

	const rows: [WikiMapRow, boolean][] = table
		.filter((row) => playable(row.map))
		.map((row) => [row, true]);
	for (const map of unlisted) {
		rows.push([await findUnlisted(map, developer), false]);
	}

	mkdirSync(LARGE_PICTURES, { recursive: true });
	const maps: VanillaMap[] = [];
	for (const [row, isListed] of rows) {
		const before = previous.find((entry) => entry.map === row.map);
		maps.push(await toEntry(row, isListed, before, options.refresh));
	}
	maps.sort((a, b) => a.map.localeCompare(b.map));

	const stale = removeStalePictures(PICTURES, new Set(maps.map((map) => map.map)));
	const text = `${JSON.stringify(maps, null, "\t")}\n`;
	if (!existsSync(OUT) || readFileSync(OUT, "utf8") !== text) {
		writeFileSync(OUT, text);
	}

	const bare = maps.filter((map) => map.image === null).map((map) => map.map);
	console.log(`unlisted maps added: ${unlisted.join(", ") || "none"}`);
	console.log(`${maps.length} maps, ${maps.length - bare.length} with a picture`);
	console.log(`no picture: ${bare.join(", ") || "none"}`);
	if (stale.length) {
		console.log(`removed old pictures: ${stale.join(", ")}`);
	}
}

await main();
