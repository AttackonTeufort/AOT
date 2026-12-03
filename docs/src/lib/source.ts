import { docs } from "collections/server";
import { type InferPageType, loader } from "fumadocs-core/source";
import { lucideIconsPlugin } from "fumadocs-core/source/lucide-icons";

import { SITE_URL } from "./site";

/**
 * Every docs page, at /docs/<slug> (the /docs part is next.config's basePath).
 * An `icon` in a page's front matter or in meta.json names a Lucide icon.
 */
export const source = loader({
	baseUrl: "/",
	plugins: [lucideIconsPlugin()],
	source: docs.toFumadocsSource(),
});

export type DocsPage = InferPageType<typeof source>;

/** Where the docs are served: next.config's basePath. */
export const DOCS_BASE = "/docs";

/** The page's absolute address, for share links and llms.txt (with next.config's trailing slash). */
export function pageAddress(page: DocsPage): string {
	const url = page.url.endsWith("/") ? page.url : `${page.url}/`;
	return `${SITE_URL}${DOCS_BASE}${url}`;
}

/**
 * The page as plain Markdown (src/app/llms.mdx), served at
 * /docs/llms.mdx/<slug>.md; the docs home is index.md.
 */
export function markdownSlug(page: DocsPage): string[] {
	const slugs = page.slugs.length > 0 ? [...page.slugs] : ["index"];
	slugs[slugs.length - 1] = `${slugs[slugs.length - 1]}.md`;
	return slugs;
}

export function markdownPath(page: DocsPage): string {
	return `${DOCS_BASE}/llms.mdx/${markdownSlug(page).join("/")}`;
}

/** The page's share picture (src/app/og), one per page. */
export function ogImageSlug(page: DocsPage): string[] {
	return [...page.slugs, "image.png"];
}

export function ogImagePath(page: DocsPage): string {
	return `${DOCS_BASE}/og/${ogImageSlug(page).join("/")}`;
}

/** A page for llms.txt readers: its title, address and description, then the text. */
export async function getLLMText(page: DocsPage): Promise<string> {
	const head = [`# ${page.data.title}`, "", `Source: ${pageAddress(page)}`];
	if (page.data.description) {
		head.push(`Description: ${page.data.description}`);
	}
	return [...head, "", await page.data.getText("processed")].join("\n");
}
