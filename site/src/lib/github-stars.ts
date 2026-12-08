// The star count of AOT-DLC, the public content pack players install to see
// AOT's robot icons and hear its sounds. The hero shows the pack's count; the
// plugin's own source (AOT_URL) is linked from the kit in aot-build.tsx.
//
// The count is read once, when the site is built (the site is static files),
// so visitors' browsers never call GitHub and no token is involved. A failed
// read gives null and the page shows the link without a number.

export const DLC_REPO = "AttackonTeufort/AOT-DLC";
export const DLC_URL = `https://github.com/${DLC_REPO}`;

/** The plugin's source: this repository. */
export const AOT_URL = "https://github.com/AttackonTeufort/AOT";

export async function getDlcStars(): Promise<number | null> {
	try {
		const response = await fetch(`https://api.github.com/repos/${DLC_REPO}`, {
			headers: {
				Accept: "application/vnd.github+json",
				"User-Agent": "aot-site-build",
			},
			signal: AbortSignal.timeout(8000),
		});
		if (!response.ok) {
			return null;
		}
		const data = (await response.json()) as { stargazers_count?: unknown };
		return typeof data.stargazers_count === "number"
			? data.stargazers_count
			: null;
	} catch {
		return null;
	}
}

/** 1234 as "1.2k", smaller counts as they are. */
export function formatStars(stars: number): string {
	return stars >= 1000
		? `${(stars / 1000).toFixed(1).replace(/\.0$/, "")}k`
		: String(stars);
}
