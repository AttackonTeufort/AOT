import { SITE_NAME } from "@/lib/site";
import { getLLMText, source } from "@/lib/source";
import { listStops } from "@/lib/stops";

// Written once at build time: the docs are static files (next.config: output export).
export const dynamic = "force-static";
export const revalidate = false;

/** Every docs page as plain Markdown, in sidebar order, in one file. */
export async function GET() {
	const pages = source.getPages();
	const ordered = listStops()
		.map((stop) => pages.find((page) => page.url === stop.url))
		.filter((page) => page !== undefined);
	// Pages the sidebar does not list still belong in the full text.
	const rest = pages.filter((page) => !ordered.includes(page));
	const texts = await Promise.all([...ordered, ...rest].map(getLLMText));

	const header = `# ${SITE_NAME} docs (full text)\n\nEvery page of the docs as plain Markdown, separated by "---".\n\n`;
	return new Response(`${header}${texts.join("\n\n---\n\n")}\n`, {
		headers: { "Content-Type": "text/plain; charset=utf-8" },
	});
}
