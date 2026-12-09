/** Where the built docs are served, for share links. Set NEXT_PUBLIC_SITE_URL for another host. */
export const SITE_URL = (
	process.env.NEXT_PUBLIC_SITE_URL ?? "https://aot.titan.tf"
).replace(/\/$/, "");

/**
 * The landing page (../site). It is served at the root of the same host as
 * these docs (tools/web.ts), so by default the link stays on whatever host
 * serves the docs. Set NEXT_PUBLIC_LANDING_URL when it lives elsewhere.
 */
export const LANDING_URL = process.env.NEXT_PUBLIC_LANDING_URL ?? "/";

export const SITE_NAME = "Attack on Teufort";

// The docs link only to addresses anyone can open: the landing page and the
// public AOT-DLC content pack (lib/github-stars.ts).

/** Where the docs are served: next.config's basePath. */
export const DOCS_BASE = "/docs";
