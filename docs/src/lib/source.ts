import { docs } from "collections/server";
import { type InferPageType, loader, multiple, type PageData } from "fumadocs-core/source";
import { lucideIconsPlugin } from "fumadocs-core/source/lucide-icons";
import type { OpenAPIPageData } from "fumadocs-openapi/server";

import { apiPageMarkdown } from "./api-text";
import { restoreImageSources, rewriteDocLinks } from "./markdown-links";
import { openapi } from "./openapi";
import { DOCS_BASE, SITE_URL } from "./site";

export { DOCS_BASE };

/**
 * The plugin API reference (lib/openapi.ts): one page per tag of the OpenAPI
 * file, at /docs/api/natives, /docs/api/forwards and /docs/api/stocks. Their
 * folder's title and order are in content/docs/api/meta.json.
 */
const apiReference = await openapi.staticSource({ baseDir: "api", meta: false, per: "tag" });

/**
 * Every docs page, at /docs/<slug> (the /docs part is next.config's basePath):
 * the written pages (content/docs) and the API reference. page.type says which.
 * An `icon` in a page's front matter or in meta.json names a Lucide icon.
 */
export const source = loader(multiple({ api: apiReference, docs: docs.toFumadocsSource() }), {
	baseUrl: "/",
	plugins: [lucideIconsPlugin(), openapi.loaderPlugin()],
});

export type DocsPage = InferPageType<typeof source>;

/** A page written in content/docs, as opposed to an API reference page. */
type WrittenPage = Extract<DocsPage, { type: "docs" }>;
type ApiPage = Exclude<DocsPage, WrittenPage>;

export function isWrittenPage(page: DocsPage): page is WrittenPage {
	return page.type === "docs";
}

function isOpenAPIPageData(data: PageData): data is OpenAPIPageData {
	return "getOpenAPIPageProps" in data;
}

/**
 * An API reference page's data. The loader types the pages of a merged
 * source as plain PageData; the OpenAPI source fills in the rest.
 */
export function apiPageData(page: ApiPage): OpenAPIPageData {
	if (!isOpenAPIPageData(page.data)) {
		throw new Error(`${page.url} is not an API reference page`);
	}
	return page.data;
}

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

/**
 * A page for llms.txt readers: its title, address and description, then the
 * text. A written page's links to other pages are rewritten to their
 * /docs/... addresses; an API reference page's text is made from its OpenAPI
 * entries.
 */
export async function getLLMText(page: DocsPage): Promise<string> {
	const head = [`# ${page.data.title}`, "", `Source: ${pageAddress(page)}`];
	if (page.data.description) {
		head.push(`Description: ${page.data.description}`);
	}
	const body = isWrittenPage(page)
		? rewriteDocLinks(
				restoreImageSources(await page.data.getText("processed"), await page.data.getText("raw")),
				DOCS_BASE,
			)
		: apiPageMarkdown(apiPageData(page));
	return [...head, "", body].join("\n");
}
