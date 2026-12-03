import type { NextConfig } from "next";

// The site is plain files (out/), so any static host serves it: aot.titan.tf,
// GitHub Pages, a server owner's own web root. No Node server, no image
// optimizer: pictures ship at the size they are in public/.
const config: NextConfig = {
	images: { unoptimized: true },
	output: "export",
	poweredByHeader: false,
	reactStrictMode: true,
	trailingSlash: true,
};

export default config;
