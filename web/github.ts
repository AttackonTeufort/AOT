// The GitHub button of the landing page (site/) and the docs header (docs/):
// the GitHub mark, a star and the repository's real star count, like
// Alchemy's. It links to this repository, the plugin's source.
//
// The count is read when the pages are built (they are static files), and an
// open page reads it again from GitHub's public API at most once an hour
// (cached in sessionStorage), so a count never stays as old as the last
// deploy. No token is involved. With no count yet, or none at all, the button
// invites the first star ("Star") instead of showing a zero.

export const AOT_REPO = "AttackonTeufort/AOT";
export const AOT_URL = `https://github.com/${AOT_REPO}`;
const STARS_API = `https://api.github.com/repos/${AOT_REPO}`;

/** How long an open page keeps a count it read before it asks again. */
export const STARS_MAX_AGE_MS = 60 * 60 * 1000;

/** The GitHub mark, as svgl.app has it (library/github_light.svg): its view
 * box and its one path, an even-odd fill. It takes the colour of its button. */
export const GITHUB_MARK_BOX = "0 0 1024 1024";
export const GITHUB_MARK_PATH =
	"M512 0C229.12 0 0 229.12 0 512c0 226.56 146.56 417.92 350.08 485.76 25.6 4.48 35.2-10.88 35.2-24.32 0-12.16-.64-52.48-.64-95.36-128.64 23.68-161.92-31.36-172.16-60.16-5.76-14.72-30.72-60.16-52.48-72.32-17.92-9.6-43.52-33.28-.64-33.92 40.32-.64 69.12 37.12 78.72 52.48 46.08 77.44 119.68 55.68 149.12 42.24 4.48-33.28 17.92-55.68 32.64-68.48-113.92-12.8-232.96-56.96-232.96-252.8 0-55.68 19.84-101.76 52.48-137.6-5.12-12.8-23.04-65.28 5.12-135.68 0 0 42.88-13.44 140.8 52.48 40.96-11.52 84.48-17.28 128-17.28s87.04 5.76 128 17.28c97.92-66.56 140.8-52.48 140.8-52.48 28.16 70.4 10.24 122.88 5.12 135.68 32.64 35.84 52.48 81.28 52.48 137.6 0 196.48-119.68 240-233.6 252.8 18.56 16 34.56 46.72 34.56 94.72 0 68.48-.64 123.52-.64 140.8 0 13.44 9.6 29.44 35.2 24.32C877.44 929.92 1024 737.92 1024 512 1024 229.12 794.88 0 512 0";

/** The count in an answer of GitHub's repository API, or null. */
export function starsIn(answer: unknown): number | null {
	if (typeof answer !== "object" || answer === null) {
		return null;
	}
	const { stargazers_count: stars } = answer as { stargazers_count?: unknown };
	return typeof stars === "number" && Number.isInteger(stars) && stars >= 0 ? stars : null;
}

type Fetch = (url: string, init?: RequestInit) => Promise<Pick<Response, "json" | "ok">>;

/** Reads the star count from GitHub; null when GitHub does not answer. */
export async function fetchStars(get: Fetch = fetch, userAgent = "aot-web"): Promise<number | null> {
	try {
		const response = await get(STARS_API, {
			headers: { Accept: "application/vnd.github+json", "User-Agent": userAgent },
			signal: AbortSignal.timeout(8000),
		});
		return response.ok ? starsIn(await response.json()) : null;
	} catch {
		return null;
	}
}

/** The part of sessionStorage the count's cache uses. */
export type StarsStore = Pick<Storage, "getItem" | "setItem">;

const STORE_KEY = "aot-github-stars";

/** The question to GitHub that is on its way, if any. A page with more than
 * one button (the docs' header and sidebar) asks once, not once a button. */
let asking: Promise<number | null> | null = null;

/**
 * The count for an open page: the one it read in the last hour, else a fresh
 * one from GitHub (kept for the hour), else null (the page keeps the count it
 * was built with).
 */
export async function liveStars(store: StarsStore | null, now: number, get: Fetch = fetch): Promise<number | null> {
	try {
		const kept = JSON.parse(store?.getItem(STORE_KEY) ?? "null") as { at?: unknown; stars?: unknown } | null;
		if (kept && typeof kept.at === "number" && now - kept.at >= 0 && now - kept.at < STARS_MAX_AGE_MS) {
			const stars = starsIn({ stargazers_count: kept.stars });
			if (stars !== null) {
				return stars;
			}
		}
	} catch {
		// A broken or unreadable entry: ask GitHub.
	}
	asking ??= fetchStars(get).finally(() => {
		asking = null;
	});
	const stars = await asking;
	if (stars !== null) {
		try {
			store?.setItem(STORE_KEY, JSON.stringify({ at: now, stars }));
		} catch {
			// Storage full or off: the next page asks again.
		}
	}
	return stars;
}

/** 1234 as "1.2k", smaller counts as they are, and no count or none as "Star". */
export function starsText(stars: number | null): string {
	if (!stars) {
		return "Star";
	}
	return stars >= 1000 ? `${(stars / 1000).toFixed(1).replace(/\.0$/, "")}k` : String(stars);
}

/** What a screen reader says for the button. */
export function starsLabel(stars: number | null): string {
	if (stars === null) {
		return "Attack on Teufort on GitHub";
	}
	return `Attack on Teufort on GitHub, ${stars} ${stars === 1 ? "star" : "stars"}`;
}

/**
 * For a button on an open page: reads the live count (liveStars) and hands it
 * to `show` unless the button is gone by then. Answers the function that
 * marks it gone (a React effect's cleanup).
 */
export function followStars(show: (stars: number) => void, get: Fetch = fetch): () => void {
	let open = true;
	let store: StarsStore | null = null;
	try {
		store = window.sessionStorage;
	} catch {
		store = null;
	}
	liveStars(store, Date.now(), get).then((stars) => {
		if (open && stars !== null) {
			show(stars);
		}
	});
	return () => {
		open = false;
	};
}
