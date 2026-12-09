import type { MetadataRoute } from "next";

import { DOCS_SITEMAP_URL, SITEMAP_URL } from "@/lib/seo";

// Written once at build time: the site is static files (next.config: output export).
export const dynamic = "force-static";

/**
 * /robots.txt for the whole host (tools/web.ts serves the docs under /docs):
 * every page may be read, and both sitemaps are named.
 */
export default function robots(): MetadataRoute.Robots {
	return {
		rules: { allow: "/", userAgent: "*" },
		sitemap: [SITEMAP_URL, DOCS_SITEMAP_URL],
	};
}
