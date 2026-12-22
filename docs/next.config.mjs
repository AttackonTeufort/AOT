import { fileURLToPath } from "node:url";

import { createMDX } from "fumadocs-mdx/next";

const withMDX = createMDX();

/** The repository: the docs use code they share with the landing page (../web). */
const repoRoot = fileURLToPath(new URL("..", import.meta.url));

/*
 * The docs are plain files (out/) served under /docs, next to the landing
 * page (../site), on any static host. No Node server: search reads an index
 * built with the pages (src/app/api/search.json/route.ts).
 */
/** @type {import('next').NextConfig} */
const config = {
	// No AGENTS.md written into this folder by next dev.
	agentRules: false,
	basePath: "/docs",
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

export default withMDX(config);
