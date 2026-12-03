import { notFound } from "next/navigation";

import { getLLMText, markdownSlug, source } from "@/lib/source";

// One file per page, written at build time: /docs/llms.mdx/<slug>.md.
export const dynamic = "force-static";
export const dynamicParams = false;
export const revalidate = false;

type Context = { params: Promise<{ slug: string[] }> };

/** Each page as plain Markdown, for "Copy Markdown" and AI tools. */
export async function GET(_request: Request, context: Context) {
	const { slug } = await context.params;
	const wanted = slug.join("/");
	const page = source.getPages().find((entry) => markdownSlug(entry).join("/") === wanted);
	if (!page) {
		notFound();
	}
	return new Response(await getLLMText(page), {
		headers: { "Content-Type": "text/markdown; charset=utf-8" },
	});
}

export function generateStaticParams() {
	return source.getPages().map((page) => ({ slug: markdownSlug(page) }));
}
