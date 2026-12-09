import { DocsLayout } from "fumadocs-ui/layouts/docs";
import { RootProvider } from "fumadocs-ui/provider/next";
import type { Metadata, Viewport } from "next";

import { buildIdFromEnv, freshBuildScript } from "@web/fresh-build";
import { fetchStars } from "@web/github";

import DocsSearch from "@/components/search";
import { API_LABELS } from "@/lib/api-labels";
import { baseOptions } from "@/lib/layout.shared";
import { SITE_NAME, SITE_URL } from "@/lib/site";
import { source } from "@/lib/source";

import "./global.css";

export const metadata: Metadata = {
	description:
		"How to host Attack on Teufort, add maps and missions, and build plugins on its API.",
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

/** Day and night, as the landing page. */
export const viewport: Viewport = {
	colorScheme: "light dark",
	themeColor: [
		{ color: "#ead9b3", media: "(prefers-color-scheme: light)" },
		{ color: "#16212a", media: "(prefers-color-scheme: dark)" },
	],
};

export default async function Layout({ children }: { children: React.ReactNode }) {
	const stars = await fetchStars(fetch, "aot-docs-build");
	return (
		<html lang="en" suppressHydrationWarning>
			<head>
				<script
					// biome-ignore lint/security/noDangerouslySetInnerHtml: the site's own code with the build id (../web/fresh-build.ts)
					dangerouslySetInnerHTML={{ __html: freshBuildScript(buildIdFromEnv(process.env)) }}
				/>
			</head>
			<body className="aot-docs flex min-h-screen flex-col">
				<RootProvider i18n={{ translations: API_LABELS }} search={{ SearchDialog: DocsSearch }}>
					<DocsLayout tree={source.getPageTree()} {...baseOptions(stars)}>
						{children}
					</DocsLayout>
				</RootProvider>
			</body>
		</html>
	);
}
