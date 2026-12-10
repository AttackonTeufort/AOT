import { fileURLToPath } from "node:url";

import type { NextConfig } from "next";

/** The repository: the site uses code it shares with the docs (../web). */
const repoRoot = fileURLToPath(new URL("..", import.meta.url));

// The site is plain files (out/), so any static host serves it: aot.titan.tf,
// GitHub Pages, a server owner's own web root. No Node server, no image
// optimizer: pictures ship at the size they are in public/.
const config: NextConfig = {
	// No AGENTS.md written into this folder by next dev.
	agentRules: false,
	// The page's styles go into the HTML as <style>, not a stylesheet link:
	// a phone paints after one download instead of two in a row.
	experimental: { inlineCss: true },
	images: { unoptimized: true },
	output: "export",
	outputFileTracingRoot: repoRoot,
	poweredByHeader: false,
	reactStrictMode: true,
	trailingSlash: true,
	turbopack: { root: repoRoot },
};

export default config;
