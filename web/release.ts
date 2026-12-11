// The Install button of the landing page (site/): a link straight to the zip
// of AOT's latest release on GitHub, with its version beside it.
//
// Like the star count (github.ts), the release is read when the pages are
// built, and an open page reads it again from GitHub's public API at most
// once an hour (cached in sessionStorage), so a new release shows without a
// deploy. No token is involved. While the repository has no release the
// button is not drawn at all: there is nothing to download.

import { AOT_REPO, AOT_URL } from "./github";

export const RELEASES_URL = `${AOT_URL}/releases`;
export const LATEST_RELEASE_URL = `${RELEASES_URL}/latest`;
export const LATEST_RELEASE_API = `https://api.github.com/repos/${AOT_REPO}/releases/latest`;

/** How long an open page keeps a release it read before it asks again. */
export const RELEASE_MAX_AGE_MS = 60 * 60 * 1000;

/** A published release: its version without the tag's "v", and its zip. */
export type Release = { version: string; zip: string };

const ZIP_HOST = `${AOT_URL}/releases/download/`;

/** True for a release's own zip on GitHub, and nothing else. */
function isZipLink(link: unknown): link is string {
	return typeof link === "string" && link.startsWith(ZIP_HOST) && link.endsWith(".zip");
}

/** The release in an answer of GitHub's latest-release API, or null. */
export function releaseIn(answer: unknown): Release | null {
	if (typeof answer !== "object" || answer === null) {
		return null;
	}
	const { assets, draft, tag_name: tag } = answer as { assets?: unknown; draft?: unknown; tag_name?: unknown };
	if (typeof tag !== "string" || tag === "" || draft === true || !Array.isArray(assets)) {
		return null;
	}
	for (const asset of assets as { browser_download_url?: unknown }[]) {
		if (isZipLink(asset?.browser_download_url)) {
			return { version: tag.replace(/^v/, ""), zip: asset.browser_download_url };
		}
	}
	return null;
}

type Fetch = (url: string, init?: RequestInit) => Promise<Pick<Response, "json" | "ok">>;

/** Reads the latest release from GitHub; null when there is none or GitHub does not answer. */
export async function fetchRelease(get: Fetch = fetch, userAgent = "aot-web"): Promise<Release | null> {
	try {
		const response = await get(LATEST_RELEASE_API, {
			headers: { Accept: "application/vnd.github+json", "User-Agent": userAgent },
			signal: AbortSignal.timeout(8000),
		});
		return response.ok ? releaseIn(await response.json()) : null;
	} catch {
		return null;
	}
}

/** The part of sessionStorage the release's cache uses. */
export type ReleaseStore = Pick<Storage, "getItem" | "setItem">;

const STORE_KEY = "aot-github-release";

/** A release as kept in the cache, checked again on the way out. */
function keptRelease(kept: unknown): Release | null {
	if (typeof kept !== "object" || kept === null) {
		return null;
	}
	const { version, zip } = kept as { version?: unknown; zip?: unknown };
	return typeof version === "string" && version !== "" && isZipLink(zip) ? { version, zip } : null;
}

/**
 * The release for an open page: the one it read in the last hour, else a
 * fresh one from GitHub (kept for the hour), else null (the page keeps the
 * release it was built with).
 */
export async function liveRelease(store: ReleaseStore | null, now: number, get: Fetch = fetch): Promise<Release | null> {
	try {
		const kept = JSON.parse(store?.getItem(STORE_KEY) ?? "null") as { at?: unknown; release?: unknown } | null;
		if (kept && typeof kept.at === "number" && now - kept.at >= 0 && now - kept.at < RELEASE_MAX_AGE_MS) {
			const release = keptRelease(kept.release);
			if (release !== null) {
				return release;
			}
		}
	} catch {
		// A broken or unreadable entry: ask GitHub.
	}
	const release = await fetchRelease(get);
	if (release !== null) {
		try {
			store?.setItem(STORE_KEY, JSON.stringify({ at: now, release }));
		} catch {
			// Storage full or off: the next page asks again.
		}
	}
	return release;
}

/** What a screen reader says for the button: the words on it first (Install
 * and the version), so voice control finds it by what it shows. */
export function releaseLabel(release: Release): string {
	return `Install v${release.version}: download Attack on Teufort ${release.version} as a zip`;
}

/**
 * For a button on an open page: reads the live release (liveRelease) and
 * hands it to `show` unless the button is gone by then. Answers the function
 * that marks it gone (a React effect's cleanup).
 */
export function followRelease(show: (release: Release) => void, get: Fetch = fetch): () => void {
	let open = true;
	let store: ReleaseStore | null = null;
	try {
		store = window.sessionStorage;
	} catch {
		store = null;
	}
	liveRelease(store, Date.now(), get).then((release) => {
		if (open && release !== null) {
			show(release);
		}
	});
	return () => {
		open = false;
	};
}
