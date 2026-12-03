import { remarkMdxMermaid } from "fumadocs-core/mdx-plugins";
import { remarkBlockId } from "fumadocs-core/mdx-plugins/remark-block-id";
import { defineConfig, defineDocs } from "fumadocs-mdx/config";
import lastModified from "fumadocs-mdx/plugins/last-modified";

/*
 * The docs pages (content/docs), read by src/lib/source.ts through
 * .source/server (the "collections/*" path in tsconfig.json).
 *
 * includeProcessedMarkdown keeps each page as plain Markdown too, for
 * llms.txt, llms-full.txt and the per-page .md files (src/app/llms*).
 */
export const docs = defineDocs({
	dir: "content/docs",
	docs: {
		postprocess: { includeProcessedMarkdown: true },
	},
});

export default defineConfig({
	// Each page's date of last change, from git (page.data.lastModified).
	// Without git history (a plain copy of the folder) pages have no date.
	plugins: [lastModified()],
	mdxOptions: {
		// ```mermaid code blocks become the <Mermaid> component
		// (src/components/mermaid.tsx); paragraphs, list items and images get
		// a stable id, so a link can point at one.
		remarkPlugins: [remarkMdxMermaid, remarkBlockId],
	},
});
