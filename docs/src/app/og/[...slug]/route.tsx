import { readFile } from "node:fs/promises";
import { join } from "node:path";
import { notFound } from "next/navigation";
import { ImageResponse } from "next/og";

import { SITE_NAME } from "@/lib/site";
import { ogImageSlug, source } from "@/lib/source";

// One 1200x630 picture per page, drawn at build time: /docs/og/<slug>/image.png.
export const dynamic = "force-static";
export const dynamicParams = false;
export const revalidate = false;

type Context = { params: Promise<{ slug: string[] }> };

const ASSETS = join(process.cwd(), "public", "assets");

/** The page head's look: slate band, cream lettering, TF2 orange sticker. */
export async function GET(_request: Request, context: Context) {
	const { slug } = await context.params;
	const wanted = slug.join("/");
	const page = source.getPages().find((entry) => ogImageSlug(entry).join("/") === wanted);
	if (!page) {
		notFound();
	}
	const [build, secondary, logo] = await Promise.all([
		readFile(join(ASSETS, "tf2", "tf2-build.ttf")),
		readFile(join(ASSETS, "tf2", "tf2-secondary.ttf")),
		readFile(join(ASSETS, "logo", "aot-logo-white.svg")),
	]);
	const logoSrc = `data:image/svg+xml;base64,${logo.toString("base64")}`;

	return new ImageResponse(
		<div
			style={{
				background: "#17232d",
				color: "#f1e6cc",
				display: "flex",
				flexDirection: "column",
				height: "100%",
				justifyContent: "space-between",
				padding: "64px 72px",
				width: "100%",
			}}
		>
			<div style={{ alignItems: "center", display: "flex", gap: 28 }}>
				{/* biome-ignore lint/performance/noImgElement: drawn by next/og, not a page */}
				<img alt="" height={90} src={logoSrc} width={324} />
				<span
					style={{
						background: "#e8853d",
						borderRadius: 8,
						color: "#1b1310",
						fontFamily: "TF2 Secondary",
						fontSize: 30,
						padding: "6px 18px",
					}}
				>
					Docs
				</span>
			</div>
			<div style={{ display: "flex", flexDirection: "column", gap: 20 }}>
				<div style={{ fontFamily: "TF2 Build", fontSize: 76, lineHeight: 1.05 }}>{page.data.title}</div>
				{page.data.description ? (
					<div style={{ color: "#c9bfa6", fontFamily: "TF2 Secondary", fontSize: 34, lineHeight: 1.3 }}>
						{page.data.description}
					</div>
				) : null}
			</div>
			<div style={{ color: "#7fdbe4", fontFamily: "TF2 Secondary", fontSize: 28 }}>{SITE_NAME}</div>
		</div>,
		{
			fonts: [
				{ data: build, name: "TF2 Build", style: "normal", weight: 400 },
				{ data: secondary, name: "TF2 Secondary", style: "normal", weight: 400 },
			],
			height: 630,
			width: 1200,
		},
	);
}

export function generateStaticParams() {
	return source.getPages().map((page) => ({ slug: ogImageSlug(page) }));
}
