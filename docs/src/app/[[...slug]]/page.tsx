import { DocsBody, DocsPage } from "fumadocs-ui/layouts/docs/page";
import { createRelativeLink } from "fumadocs-ui/mdx";
import type { Metadata } from "next";
import { notFound } from "next/navigation";

import PageFooter from "@/components/page-footer";
import PageHead from "@/components/page-head";
import { getMDXComponents } from "@/mdx-components";
import { source } from "@/lib/source";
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

	return (
		<>
			{/* Next scrolls a new page to its first element. Without this one that
			    is the sticky table of contents, which Next skips, so a link
			    clicked far down a page opened the next page far down too. */}
			<div aria-hidden className="aot-page-top" />
			<DocsPage footer={{ enabled: false }} toc={page.data.toc}>
				<PageHead home={page.url === "/"} stop={stop} />
				<DocsBody data-home={page.url === "/" ? "" : undefined}>
					<MDX components={getMDXComponents({ a: createRelativeLink(source, page) })} />
				</DocsBody>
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
	return { description: page.data.description, title: page.data.title };
}
