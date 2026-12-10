import type { MetadataRoute } from "next";

import { HOME_URL } from "@/lib/seo";

// Written once at build time: the site is static files (next.config: output export).
export const dynamic = "force-static";

/**
 * /sitemap.xml: the landing page, the only page of this app. The docs list
 * their own pages in /docs/sitemap.xml; robots.txt names both.
 */
export default function sitemap(): MetadataRoute.Sitemap {
	return [
		{ changeFrequency: "weekly", lastModified: new Date(), priority: 1, url: HOME_URL },
	];
}
