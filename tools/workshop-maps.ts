// The Workshop maps AOT supports out of the box: well-known community maps
// that are not built into TF2. The list is site/src/data/workshop-maps.json.
// From it come the files a release ships for them:
//
//   cfg/aot_workshop_maps.cfg       tf_workshop_map_sync for every map, so the
//                                   server downloads them and keeps them current
//   cfg/mapcycle_aot_workshop.txt   a map cycle of them (workshop/<id>)
//   docs/content/docs/maps.mdx      the table of them, between its markers
//
//   bun tools/workshop-maps.ts            checks the list and those files (CI)
//   bun tools/workshop-maps.ts --write    writes those files from the list
//   bun tools/workshop-maps.ts --online   also asks Steam that every item is
//                                         a live TF2 map, and the Team Fortress
//                                         Wiki that none was added to TF2
//
// A map Valve has added to TF2 is a built-in map, so it must not be on the
// list too: the check fails on a map whose name, or whose name without its
// version (_rc6, _b2, _final1, _event), is a built-in map's
// (site/src/data/vanilla-maps.json), and --online fails on a Workshop item
// that a built-in map's wiki page links to (Cauldron is koth_bagel_event).
// Exit code 1 on a problem.

import { readFile, writeFile } from "node:fs/promises";
import { join } from "node:path";

import { repoRoot } from "./aot-files";
import { fetchWithRetry } from "./fetch-retry";
import { BUILT_IN_LIST } from "./map-check";
import { coreMapName, type WorkshopMap, WORKSHOP_LIST, workshopProblems } from "./workshop-list";

export const WORKSHOP_CFG = "cfg/aot_workshop_maps.cfg";
export const WORKSHOP_MAPCYCLE = "cfg/mapcycle_aot_workshop.txt";
const DOCS_PAGE = "docs/content/docs/maps.mdx";
const DOCS_START = "{/* workshop-maps:start (bun tools/workshop-maps.ts --write) */}";
const DOCS_END = "{/* workshop-maps:end */}";
const MODES: Record<string, string> = { cp: "Control Point", ctf: "Capture the Flag", koth: "King of the Hill", pl: "Payload", plr: "Payload Race" };

type BuiltIn = { map: string; name: string; wikiUrl: string };

function cfgText(maps: readonly WorkshopMap[]): string {
	return [
		"// Attack on Teufort: the Workshop maps AOT supports out of the box",
		"// (site/src/data/workshop-maps.json, written by tools/workshop-maps.ts).",
		"// exec aot_workshop_maps in server.cfg: the server downloads every map",
		"// and keeps it current. Change to one with changelevel workshop/<id>.",
		"",
		...maps.map((map) => `tf_workshop_map_sync ${map.workshopId} // ${map.map}, ${map.name}`),
		"",
	].join("\n");
}

function mapcycleText(maps: readonly WorkshopMap[]): string {
	return [
		"// Attack on Teufort: the Workshop maps AOT supports out of the box, as a",
		"// map cycle (mapcyclefile mapcycle_aot_workshop.txt).",
		...maps.map((map) => `workshop/${map.workshopId}`),
		"",
	].join("\n");
}

function docsTable(maps: readonly WorkshopMap[]): string {
	const rows = [...maps]
		.sort((a, b) => (a.map < b.map ? -1 : 1))
		.map((map) => `| ${map.name} | \`${map.map}\` | ${MODES[map.map.split("_")[0] as string] ?? ""} | [${map.workshopId}](https://steamcommunity.com/sharedfiles/filedetails/?id=${map.workshopId}) |`);
	return [DOCS_START, "", `The ${maps.length} maps:`, "", "| Map | File | Mode | Workshop |", "| --- | --- | --- | --- |", ...rows, "", DOCS_END].join("\n");
}

function withDocsTable(page: string, maps: readonly WorkshopMap[]): string {
	const start = page.indexOf(DOCS_START);
	const end = page.indexOf(DOCS_END);
	if (start === -1 || end < start) {
		throw new Error(`${DOCS_PAGE} has no ${DOCS_START} ... ${DOCS_END} markers`);
	}
	return page.slice(0, start) + docsTable(maps) + page.slice(end + DOCS_END.length);
}

/** A request with a time limit and retries (tools/fetch-retry.ts); an error answer throws. */
async function okResponse(url: string, init: RequestInit = {}): Promise<Response> {
	const response = await fetchWithRetry(url, init);
	if (!response.ok) {
		throw new Error(`${url}: HTTP ${response.status}`);
	}
	return response;
}

/** What --online finds: items Steam does not serve as a TF2 map, and items a built-in map's wiki page links to. */
async function onlineProblems(maps: readonly WorkshopMap[], builtIn: readonly BuiltIn[]): Promise<string[]> {
	const problems: string[] = [];
	const body = new URLSearchParams({ itemcount: String(maps.length) });
	maps.forEach((map, index) => body.set(`publishedfileids[${index}]`, map.workshopId));
	const steam = await okResponse("https://api.steampowered.com/ISteamRemoteStorage/GetPublishedFileDetails/v1/", { body, method: "POST" });
	const items = ((await steam.json()) as { response: { publishedfiledetails: Record<string, unknown>[] } }).response.publishedfiledetails;
	for (const item of items) {
		const map = maps.find((entry) => entry.workshopId === item.publishedfileid);
		if (item.result !== 1 || item.consumer_app_id !== 440 || item.banned) {
			problems.push(`${map?.map ?? item.publishedfileid}: Steam does not serve Workshop item ${item.publishedfileid} as a TF2 map`);
		}
	}
	const linked = new Map<string, string>();
	const titles = builtIn.map((entry) => decodeURIComponent(entry.wikiUrl.split("/wiki/")[1] ?? "").replaceAll("_", " ")).filter(Boolean);
	for (let index = 0; index < titles.length; index += 40) {
		let more: Record<string, string> = {};
		do {
			const query = new URLSearchParams({ action: "query", ellimit: "max", format: "json", prop: "extlinks", redirects: "1", titles: titles.slice(index, index + 40).join("|"), ...more });
			const page = (await (await okResponse(`https://wiki.teamfortress.com/w/api.php?${query}`)).json()) as {
				continue?: Record<string, string>;
				query: { pages: Record<string, { extlinks?: { "*": string }[]; title: string }> };
			};
			for (const wikiPage of Object.values(page.query.pages)) {
				for (const link of wikiPage.extlinks ?? []) {
					for (const match of link["*"].matchAll(/filedetails\/\?id=(\d+)/g)) linked.set(match[1] as string, wikiPage.title);
				}
			}
			more = page.continue ?? {};
			await new Promise((done) => setTimeout(done, 500));
		} while (Object.keys(more).length > 0);
	}
	for (const map of maps) {
		const page = linked.get(map.workshopId);
		if (page !== undefined) problems.push(`${map.map}: Workshop item ${map.workshopId} is in TF2 already, as ${page} (its wiki page links to it)`);
	}
	// An empty answer must not read as "no duplicates": about 160 built-in maps link their Workshop item.
	if (items.length !== maps.length) problems.push(`Steam answered for ${items.length} of ${maps.length} Workshop items`);
	if (linked.size < 100) problems.push(`the TF2 wiki gave only ${linked.size} Workshop links for the built-in maps, so the check for maps TF2 added did not run`);
	console.log(`online: Steam serves ${items.length} of ${maps.length} items; the wiki pages of TF2's maps link ${linked.size} Workshop items, ${maps.filter((map) => linked.has(map.workshopId)).length} of them on AOT's list`);
	return problems;
}

async function main() {
	const args = process.argv.slice(2);
	const maps = (await Bun.file(join(repoRoot, WORKSHOP_LIST)).json()) as WorkshopMap[];
	const builtIn = (await Bun.file(join(repoRoot, BUILT_IN_LIST)).json()) as BuiltIn[];
	const problems = workshopProblems(maps, builtIn);
	const docsPath = join(repoRoot, DOCS_PAGE);
	const wanted: [string, string][] = [
		[join(repoRoot, WORKSHOP_CFG), cfgText(maps)],
		[join(repoRoot, WORKSHOP_MAPCYCLE), mapcycleText(maps)],
		[docsPath, withDocsTable((await readFile(docsPath, "utf8")).replaceAll("\r\n", "\n"), maps)],
	];
	for (const [path, text] of wanted) {
		const now = await readFile(path, "utf8").catch(() => "");
		if (now.replaceAll("\r\n", "\n") === text) continue;
		if (args.includes("--write")) await writeFile(path, text);
		else problems.push(`${path.slice(repoRoot.length + 1)} does not match ${WORKSHOP_LIST}: run bun tools/workshop-maps.ts --write`);
	}
	if (args.includes("--online")) problems.push(...(await onlineProblems(maps, builtIn)));
	for (const problem of problems) console.log(`FAIL  ${problem}`);
	const cores = new Set(builtIn.map((entry) => coreMapName(entry.map)));
	console.log(`${maps.length} Workshop maps, none of them one of the ${builtIn.length} maps built into TF2 (${cores.size} by name without version)${problems.length > 0 ? `: ${problems.length} problems` : ""}`);
	if (problems.length > 0) process.exitCode = 1;
}

if (import.meta.main) {
	try {
		await main();
	} catch (error) {
		console.error(error instanceof Error ? error.message : String(error));
		process.exitCode = 1;
	}
}
