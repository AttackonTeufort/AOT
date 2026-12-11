import { DOCS_BASE, SITE_NAME, SITE_URL } from "./site";

export type JsonLdValue = string | number | boolean | null | undefined | JsonLdData | JsonLdValue[];
export interface JsonLdData {
	[key: string]: JsonLdValue;
}

export interface JsonLdPage {
	/** The page's absolute address. */
	url: string;
	title: string;
	description?: string;
	/** The share picture's absolute address. */
	image: string;
	lastModified?: Date;
}

const ORGANIZATION_ID = `${SITE_URL}/#organization`;
const WEBSITE_ID = `${SITE_URL}${DOCS_BASE}/#website`;

/**
 * A docs page as schema.org data: the project, the docs site, the page as a
 * TechArticle and its breadcrumb (website, docs, page).
 */
export function docsPageJsonLd(page: JsonLdPage): JsonLdData {
	const article: JsonLdData = {
		"@id": `${page.url}#article`,
		"@type": "TechArticle",
		author: { "@id": ORGANIZATION_ID },
		description: page.description,
		headline: page.title,
		image: [page.image],
		inLanguage: "en",
		isPartOf: { "@id": WEBSITE_ID },
		mainEntityOfPage: page.url,
		publisher: { "@id": ORGANIZATION_ID },
		url: page.url,
	};
	if (page.lastModified) {
		article.dateModified = page.lastModified.toISOString();
	}
	// The docs home is the "Docs" step itself, so its trail ends there.
	const docsUrl = `${SITE_URL}${DOCS_BASE}/`;
	const crumbs: JsonLdData[] = [
		{ "@type": "ListItem", item: `${SITE_URL}/`, name: SITE_NAME, position: 1 },
		{ "@type": "ListItem", item: docsUrl, name: "Docs", position: 2 },
	];
	if (page.url !== docsUrl) {
		crumbs.push({ "@type": "ListItem", item: page.url, name: page.title, position: 3 });
	}
	return {
		"@context": "https://schema.org",
		"@graph": [
			{
				"@id": ORGANIZATION_ID,
				"@type": "Organization",
				name: SITE_NAME,
				url: `${SITE_URL}/`,
			},
			{
				"@id": WEBSITE_ID,
				"@type": "WebSite",
				name: `${SITE_NAME} docs`,
				publisher: { "@id": ORGANIZATION_ID },
				url: `${SITE_URL}${DOCS_BASE}/`,
			},
			article,
			{
				"@type": "BreadcrumbList",
				itemListElement: crumbs,
			},
		],
	};
}
