import type { Metadata, Viewport } from "next";

import { SITE_DESCRIPTION, SITE_NAME, SITE_URL } from "@/lib/site";

import "../styles/base.css";

export const metadata: Metadata = {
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
				alt: SITE_NAME,
				height: 630,
				url: "/assets/aot/logo/aot-og.png",
				width: 1200,
			},
		],
		locale: "en_US",
		siteName: SITE_NAME,
		title: SITE_NAME,
		type: "website",
		url: "/",
	},
	title: { default: SITE_NAME, template: `%s | ${SITE_NAME}` },
	twitter: {
		card: "summary_large_image",
		description: SITE_DESCRIPTION,
		title: SITE_NAME,
	},
};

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
	return (
		<html lang="en">
			<body>{children}</body>
		</html>
	);
}
