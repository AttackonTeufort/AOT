// What search engines read about the landing page: its structured data
// (schema.org) and where the site's sitemaps are. The docs describe their own
// pages (../docs/src/lib/json-ld.ts) under the same organization id.

import { AOT_URL } from "@web/github";

import {
	DLC_URL,
	DOCS_URL,
	SITE_DESCRIPTION,
	SITE_NAME,
	SITE_TITLE,
	SITE_URL,
} from "./site";

/** The share picture, also the page's picture in its structured data. */
export const SHARE_IMAGE = "/assets/aot/logo/aot-og.png";

/** The landing page's address, with next.config's trailing slash. */
export const HOME_URL = `${SITE_URL}/`;

/** The docs' sitemap (docs/src/app/sitemap.ts), on the docs' own host when they have one. */
export const DOCS_SITEMAP_URL = `${DOCS_URL || SITE_URL}/docs/sitemap.xml`;

/** This page's sitemap (src/app/sitemap.ts). */
export const SITEMAP_URL = `${SITE_URL}/sitemap.xml`;

/** The square mark, the organization's logo in search results. */
export const LOGO_IMAGE = "/assets/aot/logo/aot-mark-512.png";

const ORGANIZATION_ID = `${HOME_URL}#organization`;
const WEBSITE_ID = `${HOME_URL}#website`;
const GAME_ID = `${HOME_URL}#game`;

/** Team Fortress 2, the game AOT runs in. */
const TF2 = {
	"@type": "VideoGame",
	name: "Team Fortress 2",
	sameAs: [
		"https://store.steampowered.com/app/440/Team_Fortress_2/",
		"https://en.wikipedia.org/wiki/Team_Fortress_2",
	],
};

/** The landing page as schema.org data: the project, the game mode, the site and the page. */
export function landingJsonLd() {
	return {
		"@context": "https://schema.org",
		"@graph": [
			{
				"@id": ORGANIZATION_ID,
				"@type": "Organization",
				logo: {
					"@type": "ImageObject",
					height: 512,
					url: `${SITE_URL}${LOGO_IMAGE}`,
					width: 512,
				},
				name: SITE_NAME,
				sameAs: [AOT_URL, DLC_URL],
				url: HOME_URL,
			},
			{
				"@id": GAME_ID,
				"@type": "VideoGame",
				applicationCategory: "GameApplication",
				author: { "@id": ORGANIZATION_ID },
				description: SITE_DESCRIPTION,
				gamePlatform: "PC",
				genre: ["Tower defense", "Cooperative shooter"],
				image: `${SITE_URL}${SHARE_IMAGE}`,
				isBasedOn: TF2,
				license: "https://www.gnu.org/licenses/gpl-3.0.html",
				name: SITE_NAME,
				offers: { "@type": "Offer", price: "0", priceCurrency: "USD" },
				operatingSystem: "Windows, Linux",
				playMode: "https://schema.org/CoOp",
				publisher: { "@id": ORGANIZATION_ID },
				sameAs: [AOT_URL],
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
				about: { "@id": GAME_ID },
				description: SITE_DESCRIPTION,
				inLanguage: "en",
				isPartOf: { "@id": WEBSITE_ID },
				name: SITE_TITLE,
				primaryImageOfPage: { "@type": "ImageObject", url: `${SITE_URL}${SHARE_IMAGE}` },
				url: HOME_URL,
			},
		],
	};
}

/** JSON for a script element: "<" is escaped so no text can close the element. */
export function jsonLdScript(data: unknown): string {
	return JSON.stringify(data).replace(/</g, "\\u003c");
}
