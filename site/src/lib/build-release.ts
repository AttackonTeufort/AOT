import { AOT_URL } from "@web/github";
import { fetchRelease, LATEST_RELEASE_URL, type Release } from "@web/release";

/** Sent with the build's questions to GitHub. */
export const BUILD_AGENT = "aot-site-build";

const TAG_PAGE = `${AOT_URL}/releases/tag/v`;

/** Where a link ends after its redirects, or null when it does not open. */
async function endOf(url: string): Promise<string | null> {
	try {
		const response = await fetch(url, {
			headers: { "User-Agent": BUILD_AGENT },
			method: "HEAD",
			signal: AbortSignal.timeout(8000),
		});
		return response.ok ? response.url : null;
	} catch {
		return null;
	}
}

/**
 * The latest release for the page being built. GitHub's API answers only so
 * many questions an hour from one address, and the build machines share
 * theirs: without an answer the page went out with no Install button, and
 * everything under it jumped when the button came in (#95). The release
 * page's own link has no such limit, and it ends in the version.
 */
export async function buildRelease(): Promise<Release | null> {
	const release = await fetchRelease(fetch, BUILD_AGENT);
	if (release !== null) {
		return release;
	}
	const page = await endOf(LATEST_RELEASE_URL);
	if (!page?.startsWith(TAG_PAGE)) {
		return null;
	}
	const version = page.slice(TAG_PAGE.length);
	const zip = `${AOT_URL}/releases/download/v${version}/aot-${version}.zip`;
	return (await endOf(zip)) === null ? null : { version, zip };
}
