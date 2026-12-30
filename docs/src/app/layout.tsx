import { RootProvider } from "fumadocs-ui/provider/next";
import type { Metadata, Viewport } from "next";
import { preload } from "react-dom";

import { errorReportScriptFromEnv } from "@web/error-report";
import { buildIdFromEnv, freshBuildScript } from "@web/fresh-build";
import { fetchStars } from "@web/github";

import { DocsLink } from "@/components/docs-link";
import { DocsShell } from "@/components/docs-shell";
import { LazyDocsSearch } from "@/components/search-lazy";
import { API_LABELS } from "@/lib/api-labels";
import { SITE_NAME, SITE_URL } from "@/lib/site";
import { source } from "@/lib/source";

import "./global.css";

export const metadata: Metadata = {
	description:
		"How to play Attack on Teufort, host it on your TF2 server, and add maps and missions.",
	icons: {
		apple: "/docs/assets/logo/aot-avatar-180.png",
		icon: [
			{ type: "image/svg+xml", url: "/docs/assets/logo/aot-icon.svg" },
			{ sizes: "32x32", type: "image/png", url: "/docs/assets/logo/aot-mark-32.png" },
		],
	},
	metadataBase: new URL(SITE_URL),
	title: { default: `Docs | ${SITE_NAME}`, template: `%s | ${SITE_NAME} docs` },
};

/** The TF2 faces (styles/tokens.css): every page's title and the sidebar's
 * groups. Found only in the styles, they would start late. */
const FONTS = ["/docs/assets/tf2/tf2-build.woff2", "/docs/assets/tf2/tf2-secondary.woff2"];

/** Day and night, as the landing page. */
export const viewport: Viewport = {
	// The search drawer stays above the keyboard on Android phones.
	interactiveWidget: "resizes-content",
	colorScheme: "light dark",
	themeColor: [
		{ color: "#ead9b3", media: "(prefers-color-scheme: light)" },
		{ color: "#16212a", media: "(prefers-color-scheme: dark)" },
	],
};

export default async function Layout({ children }: { children: React.ReactNode }) {
	const stars = await fetchStars(fetch, "aot-docs-build");
	for (const font of FONTS) {
		preload(font, { as: "font", crossOrigin: "anonymous", type: "font/woff2" });
	}
	return (
		<html lang="en" suppressHydrationWarning>
			<head>
				<script
					// biome-ignore lint/security/noDangerouslySetInnerHtml: the site's own code with the build id (../web/fresh-build.ts)
					dangerouslySetInnerHTML={{ __html: freshBuildScript(buildIdFromEnv(process.env)) }}
				/>
				<script
					// biome-ignore lint/security/noDangerouslySetInnerHtml: the docs' own error catcher with this build (../web/error-report.ts)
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
			<body className="aot-docs flex min-h-screen flex-col">
				<RootProvider
					components={{ Link: DocsLink }}
					i18n={{ translations: API_LABELS }}
					search={{ SearchDialog: LazyDocsSearch, preload: false }}
				>
					<DocsShell stars={stars} tree={source.getPageTree()}>
						{children}
					</DocsShell>
				</RootProvider>
			</body>
		</html>
	);
}
