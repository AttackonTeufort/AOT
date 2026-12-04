import { execFile } from "node:child_process";
import path from "node:path";
import { promisify } from "node:util";
import { remarkMdxMermaid } from "fumadocs-core/mdx-plugins";
import { remarkBlockId } from "fumadocs-core/mdx-plugins/remark-block-id";
import { defineConfig, defineDocs } from "fumadocs-mdx/config";
import lastModified from "fumadocs-mdx/plugins/last-modified";

import { createContentTimestampReader } from "./src/lib/content-timestamps";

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

const execFileAsync = promisify(execFile);

// Each page's date of last change, from git (page.data.lastModified). Without
// git history (a plain copy of the folder) pages have no date.
const getLastModified = createContentTimestampReader(async (filePath) => {
	const cwd = process.cwd();
	const { stdout } = await execFileAsync("git", ["log", "-1", "--format=%aI", "--", path.relative(cwd, filePath)], {
		cwd,
		encoding: "utf8",
		timeout: 10_000,
	});
	return stdout;
});

export default defineConfig({
	plugins: [lastModified({ versionControl: getLastModified })],
	mdxOptions: {
		// Remote images are still sized at build time, but a slow or failed
		// fetch leaves the image unsized instead of failing the build.
		remarkImageOptions: { external: { timeout: 15_000 }, onError: "ignore" },
		// ```mermaid code blocks become the <Mermaid> component
		// (src/components/mermaid.tsx); paragraphs, list items and images get
		// a stable id, and a data-feedback attribute, so a link or a comment
		// can point at one.
		remarkPlugins: [remarkMdxMermaid, [remarkBlockId, { addDataAttribute: "feedback" }]],
	},
});
