import { DocsBody, DocsPage, PageLastUpdate } from "fumadocs-ui/layouts/docs/page";
import { createRelativeLink } from "fumadocs-ui/mdx";
import type { Metadata } from "next";
import { notFound } from "next/navigation";

import JsonLd from "@/components/json-ld";
import PageActions from "@/components/page-actions";
import PageFooter from "@/components/page-footer";
import PageHead from "@/components/page-head";
import { getMDXComponents } from "@/mdx-components";
import { docsPageJsonLd } from "@/lib/json-ld";
import { REPO_URL, SITE_URL } from "@/lib/site";
import { markdownPath, ogImagePath, pageAddress, source } from "@/lib/source";
import { listStops } from "@/lib/stops";

type Props = { params: Promise<{ slug?: string[] }> };

export default async function Page(props: Props) {
	const params = await props.params;
	const page = source.getPage(params.slug);
	if (!page) {
		notFound();
	}

	const MDX = page.data.body;
	const stops = listStops();
	const at = stops.findIndex((stop) => stop.url === page.url);
	const stop = stops[at] ?? {
		description: page.data.description,
		group: "",
		groupIndex: 0,
		title: page.data.title,
		url: page.url,
	};

	const jsonLd = docsPageJsonLd({
		description: page.data.description,
		image: `${SITE_URL}${ogImagePath(page)}`,
		lastModified: page.data.lastModified,
		title: page.data.title,
		url: pageAddress(page),
	});

	return (
		<>
			<JsonLd data={jsonLd} />
			{/* Next scrolls a new page to its first element. Without this one that
			    is the sticky table of contents, which Next skips, so a link
			    clicked far down a page opened the next page far down too. */}
			<div aria-hidden className="aot-page-top" />
			<DocsPage footer={{ enabled: false }} toc={page.data.toc}>
				<PageHead home={page.url === "/"} stop={stop} />
				<PageActions
					githubUrl={`${REPO_URL}/blob/master/docs/content/docs/${page.path}`}
					markdownUrl={markdownPath(page)}
					pageUrl={pageAddress(page)}
				/>
				<DocsBody data-home={page.url === "/" ? "" : undefined}>
					<MDX components={getMDXComponents({ a: createRelativeLink(source, page) })} />
				</DocsBody>
				{page.data.lastModified ? <PageLastUpdate date={page.data.lastModified} /> : null}
				<PageFooter next={stops[at + 1]} previous={at > 0 ? stops[at - 1] : undefined} />
			</DocsPage>
		</>
	);
}

export function generateStaticParams() {
	return source.generateParams();
}

export async function generateMetadata(props: Props): Promise<Metadata> {
	const params = await props.params;
	const page = source.getPage(params.slug);
	if (!page) {
		notFound();
	}
	const image = { height: 630, url: `${SITE_URL}${ogImagePath(page)}`, width: 1200 };
	return {
		alternates: { types: { "text/markdown": `${SITE_URL}${markdownPath(page)}` } },
		description: page.data.description,
		openGraph: {
			description: page.data.description,
			images: [image],
			modifiedTime: page.data.lastModified?.toISOString(),
			title: page.data.title,
			type: "article",
			url: pageAddress(page),
		},
		title: page.data.title,
		twitter: { card: "summary_large_image", images: [image.url] },
	};
}
