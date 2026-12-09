// What search engines read about the landing page: its structured data
// (schema.org) and where the site's sitemaps are. The docs describe their own
// pages (../docs/src/lib/json-ld.ts) under the same organization id.

import { AOT_URL, DLC_URL } from "./github-stars";
import { DOCS_URL, SITE_DESCRIPTION, SITE_NAME, SITE_URL } from "./site";

/** The share picture, also the page's picture in its structured data. */
export const SHARE_IMAGE = "/assets/aot/logo/aot-og.png";

/** The landing page's address, with next.config's trailing slash. */
export const HOME_URL = `${SITE_URL}/`;

/** The docs' sitemap (docs/src/app/sitemap.ts), on the docs' own host when they have one. */
export const DOCS_SITEMAP_URL = `${DOCS_URL || SITE_URL}/docs/sitemap.xml`;

/** This page's sitemap (src/app/sitemap.ts). */
export const SITEMAP_URL = `${SITE_URL}/sitemap.xml`;

const ORGANIZATION_ID = `${HOME_URL}#organization`;
const WEBSITE_ID = `${HOME_URL}#website`;

/** The landing page as schema.org data: the project, the site and the page. */
export function landingJsonLd() {
	return {
		"@context": "https://schema.org",
		"@graph": [
			{
				"@id": ORGANIZATION_ID,
				"@type": "Organization",
				name: SITE_NAME,
				sameAs: [AOT_URL, DLC_URL],
				url: HOME_URL,
			},
			{
				"@id": WEBSITE_ID,
				"@type": "WebSite",
				description: SITE_DESCRIPTION,
				inLanguage: "en",
				name: SITE_NAME,
				publisher: { "@id": ORGANIZATION_ID },
				url: HOME_URL,
			},
			{
				"@id": `${HOME_URL}#webpage`,
				"@type": "WebPage",
				about: { "@id": ORGANIZATION_ID },
				description: SITE_DESCRIPTION,
				inLanguage: "en",
				isPartOf: { "@id": WEBSITE_ID },
				name: SITE_NAME,
				primaryImageOfPage: `${SITE_URL}${SHARE_IMAGE}`,
				url: HOME_URL,
			},
		],
	};
}

/** JSON for a script element: "<" is escaped so no text can close the element. */
export function jsonLdScript(data: unknown): string {
	return JSON.stringify(data).replace(/</g, "\\u003c");
}
