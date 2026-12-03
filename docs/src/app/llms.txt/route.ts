import { REPO_URL, SITE_NAME, SITE_URL } from "@/lib/site";
import { DOCS_BASE, markdownPath, source } from "@/lib/source";
import { listStops } from "@/lib/stops";

// Written once at build time: the docs are static files (next.config: output export).
export const dynamic = "force-static";
export const revalidate = false;

/**
 * The llms.txt index (https://llmstxt.org): every docs page in sidebar order,
 * under its group, linked to its plain Markdown copy. tools/web.ts also puts
 * it at the site root, /llms.txt.
 */
export function GET() {
	const lines = [
		`# ${SITE_NAME}`,
		"",
		"> Attack on Teufort runs Mann vs. Machine on normal TF2 maps: a standalone SourceMod plugin. These docs cover hosting it, adding maps and missions, and building on its plugin API.",
		"",
		`- Website: ${SITE_URL}/`,
		`- Docs: ${SITE_URL}${DOCS_BASE}/`,
		`- Source: ${REPO_URL}`,
		`- Every page in one file: ${SITE_URL}${DOCS_BASE}/llms-full.txt`,
	];

	let group: string | undefined;
	for (const stop of listStops()) {
		const page = source.getPages().find((entry) => entry.url === stop.url);
		if (!page) {
			continue;
		}
		if (stop.group !== group) {
			group = stop.group;
			lines.push("", `## ${group || "Start"}`, "");
		}
		const about = stop.description ? `: ${stop.description}` : "";
		lines.push(`- [${stop.title}](${SITE_URL}${markdownPath(page)})${about}`);
	}

	return new Response(`${lines.join("\n")}\n`, {
		headers: { "Content-Type": "text/plain; charset=utf-8" },
	});
}
