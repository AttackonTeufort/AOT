import type { MetadataRoute } from "next";

import { isWrittenPage, pageAddress, source } from "@/lib/source";

// Written once at build time: the docs are static files (next.config: output export).
export const dynamic = "force-static";

/**
 * /docs/sitemap.xml: every docs page, with the git date of its last change
 * where it has one (API reference pages are made from aot.inc and have none).
 * The landing page's robots.txt names this file.
 */
export default function sitemap(): MetadataRoute.Sitemap {
	return source.getPages().map((page) => ({
		lastModified: isWrittenPage(page) ? page.data.lastModified : undefined,
		url: pageAddress(page),
	}));
}
