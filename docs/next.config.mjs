import { createMDX } from "fumadocs-mdx/next";

const withMDX = createMDX();

/*
 * The docs are plain files (out/) served under /docs, next to the landing
 * page (../site), on any static host. No Node server: search reads an index
 * built with the pages (src/app/api/search/route.ts).
 */
/** @type {import('next').NextConfig} */
const config = {
	// No AGENTS.md written into this folder by next dev.
	agentRules: false,
	basePath: "/docs",
	images: { unoptimized: true },
	output: "export",
	poweredByHeader: false,
	reactStrictMode: true,
	trailingSlash: true,
};

export default withMDX(config);
