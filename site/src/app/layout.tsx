import type { Metadata, Viewport } from "next";
import { preload } from "react-dom";

import { errorReportScriptFromEnv } from "@web/error-report";
import { buildIdFromEnv, freshBuildScript } from "@web/fresh-build";

import { jsonLdScript, landingJsonLd, SHARE_IMAGE } from "@/lib/seo";
import { SITE_DESCRIPTION, SITE_NAME, SITE_TITLE, SITE_URL } from "@/lib/site";

import "../styles/base.css";

export const metadata: Metadata = {
	alternates: { canonical: "/" },
	applicationName: SITE_NAME,
	description: SITE_DESCRIPTION,
	icons: {
		apple: "/assets/aot/logo/aot-avatar-180.png",
		icon: [
			{ type: "image/svg+xml", url: "/assets/aot/logo/aot-icon.svg" },
			{
				sizes: "32x32",
				type: "image/png",
				url: "/assets/aot/logo/aot-mark-32.png",
			},
		],
	},
	metadataBase: new URL(SITE_URL),
	openGraph: {
		description: SITE_DESCRIPTION,
		images: [
			{
				alt: "Attack on Teufort: Mann vs. Machine robots on TF2's maps",
				height: 630,
				url: SHARE_IMAGE,
				width: 1200,
			},
		],
		locale: "en_US",
		siteName: SITE_NAME,
		title: SITE_TITLE,
		type: "website",
		url: "/",
	},
	title: { default: SITE_TITLE, template: `%s | ${SITE_NAME}` },
	twitter: {
		card: "summary_large_image",
		description: SITE_DESCRIPTION,
		title: SITE_TITLE,
	},
};

/** The TF2 faces (base.css). The title and every heading above the fold use
 * them; found only in the page's styles, they start late and the header
 * swaps its letters in after the photo is up. */
const FONTS = ["/assets/tf2/tf2-build.woff2", "/assets/tf2/tf2-secondary.woff2"];

/** Day and night both: the browser bar and built-in controls follow. */
export const viewport: Viewport = {
	colorScheme: "light dark",
	themeColor: [
		{ color: "#ead9b3", media: "(prefers-color-scheme: light)" },
		{ color: "#16212a", media: "(prefers-color-scheme: dark)" },
	],
};

export default function RootLayout({
	children,
}: Readonly<{ children: React.ReactNode }>) {
	for (const font of FONTS) {
		preload(font, { as: "font", crossOrigin: "anonymous", type: "font/woff2" });
	}
	return (
		<html lang="en">
			<head>
				<script
					// biome-ignore lint/security/noDangerouslySetInnerHtml: the site's own code with the build id (../web/fresh-build.ts)
					dangerouslySetInnerHTML={{ __html: freshBuildScript(buildIdFromEnv(process.env)) }}
				/>
				<script
					// biome-ignore lint/security/noDangerouslySetInnerHtml: the site's own error catcher with this build (../web/error-report.ts)
					dangerouslySetInnerHTML={{ __html: errorReportScriptFromEnv(process.env) }}
				/>
				{/* Page views go to our own Plausible (data.amajor.ai): no cookies, live site only. */}
				{process.env.NODE_ENV === "production" && (
					<script
						data-domain="aot.titan.tf"
						defer
						src="https://data.amajor.ai/js/script.outbound-links.js"
					/>
				)}
			</head>
			<body>
				{children}
				<script
					// biome-ignore lint/security/noDangerouslySetInnerHtml: JSON built at build time from the site's own constants
					dangerouslySetInnerHTML={{ __html: jsonLdScript(landingJsonLd()) }}
					type="application/ld+json"
				/>
			</body>
		</html>
	);
}
