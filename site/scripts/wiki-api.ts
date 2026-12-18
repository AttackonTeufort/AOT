// Polite requests to the Team Fortress Wiki: one at a time, a short pause
// between them, a User-Agent that says who is asking, a time limit, and a
// retry or two when the wiki is busy or the connection drops. Plus the
// lookups scripts/vanilla-maps.ts needs: a page's HTML, and the page and
// picture of a map the list of maps does not have.

import { fetchWithRetry, isRetryableStatus } from "../../tools/fetch-retry";
import { readPicture, WIKI, type WikiPicture } from "./wiki-map-table";

const USER_AGENT = "AOT-site-build/1.0";
const API = `${WIKI}/w/api.php`;
/** Pause between two requests, in milliseconds. */
const PAUSE = 350;
const RETRIES = 3;
/** Time limit of one request, in milliseconds. */
const TIMEOUT = 30_000;

let last = 0;

const sleep = (milliseconds: number) => new Promise((done) => setTimeout(done, milliseconds));

/** GETs a wiki URL, after the pause; null on 404. Retries 429 and 5xx. */
export async function wikiGet(url: string): Promise<Response | null> {
	for (let attempt = 0; ; attempt++) {
		const wait = last + PAUSE * (attempt + 1) - Date.now();
		if (wait > 0) {
			await sleep(wait);
		}
		last = Date.now();
		// One try per round here, so the pause above stays between every two
		// requests; fetchWithRetry adds the time limit.
		let response: Response;
		try {
			response = await fetchWithRetry(url, { headers: { "User-Agent": USER_AGENT } }, { attempts: 1, timeoutMs: TIMEOUT });
		} catch (error) {
			// A dropped connection or no answer in time: like a busy wiki.
			if (attempt < RETRIES) {
				await sleep(2000 * (attempt + 1));
				continue;
			}
			throw error;
		}
		if (response.status === 404) {
			return null;
		}
		if (response.ok) {
			return response;
		}
		if (isRetryableStatus(response.status) && attempt < RETRIES) {
			await sleep(2000 * (attempt + 1));
			continue;
		}
		throw new Error(`${url}: HTTP ${response.status}`);
	}
}

async function api<T>(params: Record<string, string>): Promise<T> {
	const query = new URLSearchParams({ ...params, format: "json", formatversion: "2" });
	const response = await wikiGet(`${API}?${query}`);
	if (!response) {
		throw new Error(`${API}: not found`);
	}
	const body = (await response.json()) as T & { error?: { info?: string } };
	if (body.error) {
		throw new Error(`wiki API: ${body.error.info ?? "error"}`);
	}
	return body;
}

/** A page's rendered HTML. */
export async function pageHtml(page: string): Promise<string> {
	const body = await api<{ parse: { text: string } }>({ action: "parse", page, prop: "text" });
	return body.parse.text;
}

/** The English page a full-text search for a map's file name finds first,
 * or null. Translations ("Cloak (Control Point)/de") count as their page. */
export async function findMapPage(map: string): Promise<string | null> {
	const body = await api<{ query: { search: { title: string }[] } }>({
		action: "query",
		list: "search",
		srlimit: "10",
		srprop: "",
		srsearch: map,
		srwhat: "text",
	});
	const titles = body.query.search.map((hit) => hit.title.replace(/\/[a-z-]+$/, ""));
	return titles[0] ?? null;
}

interface ImageInfo {
	query: {
		pages: {
			missing?: boolean;
			title: string;
			imageinfo?: { url: string; width: number; height: number }[];
		}[];
	};
}

/** A file on the wiki by name ("Cp_cloak.png"), or null when there is none. */
async function wikiFile(file: string): Promise<WikiPicture | null> {
	const body = await api<ImageInfo>({
		action: "query",
		iiprop: "url|size",
		prop: "imageinfo",
		titles: `File:${file}`,
	});
	const info = body.query.pages[0]?.imageinfo?.[0];
	if (!info) {
		return null;
	}
	const path = new URL(info.url).pathname;
	return readPicture(
		`<img src="${path}" data-file-width="${info.width}" data-file-height="${info.height}">`
	);
}

const PICTURE = /\.(png|jpe?g|webp)$/i;

/** A map's picture by the wiki's naming habit, the file name with a capital
 * ("Cp_cloak.png"), else the first picture on its page named after it. */
export async function findMapPicture(map: string, page: string | null): Promise<WikiPicture | null> {
	const named = `${map[0]?.toUpperCase()}${map.slice(1)}`;
	for (const extension of [".png", ".jpg"]) {
		const picture = await wikiFile(`${named}${extension}`);
		if (picture) {
			return picture;
		}
	}
	if (page === null) {
		return null;
	}
	const body = await api<{ parse: { images: string[] } }>({
		action: "parse",
		page,
		prop: "images",
	});
	const own = body.parse.images.find(
		(file) => PICTURE.test(file) && file.toLowerCase().startsWith(named.toLowerCase())
	);
	return own ? wikiFile(own) : null;
}
