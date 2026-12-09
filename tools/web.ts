// The Attack on Teufort website in one folder, ready for any static host
// (aot.titan.tf, GitHub Pages, a server owner's own web root):
//
//   bun tools/web.ts [--out dist/web] [--no-build]
//
// 1. Builds the landing page (site/, next build to site/out) and the docs
//    (docs/, next build under /docs to docs/out). --no-build takes the out/
//    folders as they are.
// 2. Copies site/out to <out> and docs/out to <out>/docs, so the landing
//    page's "/docs/..." links and the docs' own links all resolve on one host.
// 3. Copies the docs' llms.txt and llms-full.txt to <out> as well.
// 4. Checks the result: both index pages are there, the docs pages the
//    landing page links to exist, and the landing page has no docs/ folder or
//    llms files of its own that the docs would overwrite.

import { spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { cp, mkdir, rm } from "node:fs/promises";
import { join, resolve } from "node:path";

import { repoRoot } from "./aot-files";

const SITE = join(repoRoot, "site");
const DOCS = join(repoRoot, "docs");
/** Docs pages the landing page links to (site/src: docsUrl). */
const LINKED_DOCS = ["install", "maps", "missions", "plugin-api"];
/** The docs' llms.txt files, also copied to the site root. */
const LLMS_FILES = ["llms.txt", "llms-full.txt"];

function readArgs(argv: readonly string[]) {
	const options = { build: true, out: join(repoRoot, "dist", "web") };
	for (let index = 0; index < argv.length; index++) {
		const name = argv[index];
		if (name === "--no-build") {
			options.build = false;
		} else if (name === "--out" && argv[index + 1] !== undefined) {
			options.out = resolve(argv[++index] as string);
		} else {
			throw new Error(`unknown option ${name}; use --out <folder> or --no-build`);
		}
	}
	return options;
}

/** Runs "bun run build" in a folder, with its output on the console. */
function build(folder: string) {
	console.log(`building ${folder}`);
	const result = spawnSync(process.execPath, ["run", "build"], { cwd: folder, stdio: "inherit" });
	if (result.status !== 0) {
		throw new Error(`bun run build failed in ${folder}`);
	}
}

function need(path: string, what: string) {
	if (!existsSync(path)) {
		throw new Error(`${what} is missing: ${path}`);
	}
}

async function main() {
	const options = readArgs(process.argv.slice(2));
	if (options.build) {
		build(SITE);
		build(DOCS);
	}
	const siteOut = join(SITE, "out");
	const docsOut = join(DOCS, "out");
	need(join(siteOut, "index.html"), "the landing page (site/out)");
	need(join(docsOut, "index.html"), "the docs (docs/out)");
	if (existsSync(join(siteOut, "docs"))) {
		throw new Error("site/out has a docs/ folder of its own; the docs would overwrite it");
	}
	await rm(options.out, { force: true, recursive: true });
	await mkdir(options.out, { recursive: true });
	await cp(siteOut, options.out, { recursive: true });
	await cp(docsOut, join(options.out, "docs"), { recursive: true });
	for (const page of LINKED_DOCS) {
		need(join(options.out, "docs", page, "index.html"), `the docs page /docs/${page}/ the landing page links to`);
	}
	// AI tools look for llms.txt at the root of a host, so the docs' copies
	// (docs/src/app/llms*.txt) go there too. Their links are absolute.
	for (const name of LLMS_FILES) {
		need(join(docsOut, name), `the docs' ${name}`);
		if (existsSync(join(siteOut, name))) {
			throw new Error(`site/out has a ${name} of its own; the docs' copy would overwrite it`);
		}
		await cp(join(docsOut, name), join(options.out, name));
	}
	need(join(options.out, "docs", "llms.mdx", "install.md"), "the Markdown copy of /docs/install/");
	// What search engines look for: robots.txt names both sitemaps.
	need(join(options.out, "robots.txt"), "robots.txt (site/src/app/robots.ts)");
	need(join(options.out, "sitemap.xml"), "the landing page's sitemap (site/src/app/sitemap.ts)");
	need(join(options.out, "docs", "sitemap.xml"), "the docs' sitemap (docs/src/app/sitemap.ts)");
	console.log(`web: ${options.out} (landing page at /, docs at /docs/)`);
}

try {
	await main();
} catch (error) {
	console.error(error instanceof Error ? error.message : String(error));
	process.exitCode = 1;
}
