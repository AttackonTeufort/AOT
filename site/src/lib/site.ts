// The site's address and the links it shares with the page parts.

/** Where the built site is served. Set NEXT_PUBLIC_SITE_URL for another host. */
export const SITE_URL = (
	process.env.NEXT_PUBLIC_SITE_URL ?? "https://aot.titan.tf"
).replace(/\/$/, "");

/**
 * The docs' host. AOT's docs (../docs) are served under /docs on the same
 * host as this page (tools/web.ts), so by default the links stay on whatever
 * host serves the page. Set NEXT_PUBLIC_DOCS_URL when the docs live elsewhere.
 */
export const DOCS_URL = (process.env.NEXT_PUBLIC_DOCS_URL ?? "").replace(
	/\/$/,
	"",
);

/**
 * The address of a docs page, such as "/docs/install". It ends in a slash, as
 * the docs are served: without it the server answers with two redirects first.
 */
export function docsUrl(path = "/docs"): string {
	return `${DOCS_URL}${path.startsWith("/") ? path : `/${path}`}`.replace(/\/?(#.*)?$/, "/$1");
}

export const SITE_NAME = "Attack on Teufort";

/** The landing page's title in search results and shares: the name and what it is. */
export const SITE_TITLE = `${SITE_NAME}: Mann vs. Machine on every TF2 map`;

export const SITE_DESCRIPTION =
	"Attack on Teufort: Mann vs. Machine on every TF2 map, with missions written for 2Fort, Badlands, Foundry, Viaduct and Upward.";

/** AOT-DLC, the public content pack of robot icons and sounds (2021), named in the structured data. */
export const DLC_URL = "https://github.com/AttackonTeufort/AOT-DLC";
