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
export const STARS_API = `https://api.github.com/repos/${AOT_REPO}`;

/** How long an open page keeps a count it read before it asks again. */
export const STARS_MAX_AGE_MS = 60 * 60 * 1000;

/** The GitHub mark (16 x 16 view box), as GitHub ships it. */
export const GITHUB_MARK_PATH =
	"M8 0C3.58 0 0 3.58 0 8c0 3.54 2.29 6.53 5.47 7.59.4.07.55-.17.55-.38 0-.19-.01-.82-.01-1.49-2.01.37-2.53-.49-2.69-.94-.09-.23-.48-.94-.82-1.13-.28-.15-.68-.52-.01-.53.63-.01 1.08.58 1.23.82.72 1.21 1.87.87 2.33.66.07-.52.28-.87.51-1.07-1.78-.2-3.64-.89-3.64-3.95 0-.87.31-1.59.82-2.15-.08-.2-.36-1.02.08-2.12 0 0 .67-.21 2.2.82.64-.18 1.32-.27 2-.27.68 0 1.36.09 2 .27 1.53-1.04 2.2-.82 2.2-.82.44 1.1.16 1.92.08 2.12.51.56.82 1.27.82 2.15 0 3.07-1.87 3.75-3.65 3.95.29.25.54.73.54 1.48 0 1.07-.01 1.93-.01 2.2 0 .21.15.46.55.38A8.013 8.013 0 0016 8c0-4.42-3.58-8-8-8z";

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
	const stars = await fetchStars(get);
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
