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
// 4. Writes /version.json: the id of this build, which open pages poll to
//    load the new deploy by themselves (web/fresh-build.ts), and what the
//    build is: AOT's version, the commit, its GitHub link and the build time
//    (web/build-info.ts). Both builds get the same id through AOT_BUILD_ID
//    (the one given, else the commit and the time) and the same version,
//    commit and time, which their foot shows ("Version 1.1.2 · Build
//    abc1234"). The commit: AOT_COMMIT, else git, else the one GitHub's
//    tarball writes (tools/build-commit.ts).
// 5. Checks the result: both index pages are there and carry the build id
//    and the build's commit link, the docs pages the landing page links to exist, and the landing page has
//    no docs/ folder or llms files of its own that the docs would overwrite.

import { spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { cp, mkdir, readFile, rm, writeFile } from "node:fs/promises";
import { join, resolve } from "node:path";

import { type BuildInfo, buildInfoEnv, commitUrl, versionFile } from "../web/build-info";
import { buildIdFromEnv, DEV_BUILD } from "../web/fresh-build";
import { aotVersion, repoRoot } from "./aot-files";
import { buildCommit, buildTime } from "./build-commit";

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

/** A build time as the build id carries it: 20261213T031500Z. */
function stamp(time: string): string {
	return time.replace(/[-:]/g, "");
}

/**
 * This build's id: AOT_BUILD_ID when it is given, else the commit (when it is
 * known, tools/build-commit.ts) and the time.
 */
function buildId(info: BuildInfo, time: string): string {
	const given = buildIdFromEnv(process.env);
	if (given !== DEV_BUILD) {
		return given;
	}
	return info.commit ? `${info.commit.slice(0, 12)}-${stamp(time)}` : `build-${stamp(time)}`;
}

/**
 * With --no-build, what the pages built before are: the commit and the time
 * only when their id names them (an id this tool made from this checkout), so
 * /version.json never claims a commit the pages were not built from.
 */
function builtInfo(built: string, info: BuildInfo): BuildInfo {
	const match = /^([0-9a-f]{12})-(\d{4})(\d\d)(\d\d)T(\d\d)(\d\d)(\d\d)Z$/.exec(built);
	if (!match) {
		return { builtAt: null, commit: null, version: info.version };
	}
	const [, short = "", year, month, day, hour, minute, second] = match;
	return {
		builtAt: `${year}-${month}-${day}T${hour}:${minute}:${second}Z`,
		commit: info.commit?.startsWith(short) ? info.commit : null,
		version: info.version,
	};
}

/** Runs "bun run build" in a folder, with its output on the console. */
function build(folder: string, id: string, info: BuildInfo) {
	console.log(`building ${folder} (build ${id})`);
	// The pages say what this build is (web/build-info.ts), nothing given from outside.
	const { AOT_BUILT_AT: _time, AOT_COMMIT: _commit, AOT_VERSION: _version, ...env } = process.env;
	const result = spawnSync(process.execPath, ["run", "build"], {
		cwd: folder,
		env: { ...env, ...buildInfoEnv(info), AOT_BUILD_ID: id },
		stdio: "inherit",
	});
	if (result.status !== 0) {
		throw new Error(`bun run build failed in ${folder}`);
	}
}

function need(path: string, what: string) {
	if (!existsSync(path)) {
		throw new Error(`${what} is missing: ${path}`);
	}
}

/** The build id written into a built page (web/fresh-build.ts), or "dev". */
async function pageBuild(page: string): Promise<string> {
	const match = /\(window,"([\w.-]{1,80})",/.exec(await readFile(page, "utf8"));
	return match?.[1] ?? DEV_BUILD;
}

async function main() {
	const options = readArgs(process.argv.slice(2));
	const time = buildTime();
	const current: BuildInfo = { builtAt: time, commit: buildCommit(), version: await aotVersion() };
	const id = buildId(current, time);
	if (options.build) {
		build(SITE, id, current);
		build(DOCS, id, current);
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
	// The build id, polled by open pages. With --no-build, the pages' own id.
	const built = options.build ? id : await pageBuild(join(options.out, "index.html"));
	const info = options.build ? current : builtInfo(built, current);
	for (const page of [join(options.out, "index.html"), join(options.out, "docs", "index.html")]) {
		const html = await readFile(page, "utf8");
		if (built !== DEV_BUILD && !html.includes(JSON.stringify(built))) {
			throw new Error(`${page} was not built as ${built}; build the landing and docs together with this tool`);
		}
		// The foot's build link (site: aot-extras.tsx, docs: build-line.tsx).
		if (info.commit && !html.includes(commitUrl(info.commit))) {
			throw new Error(`${page} does not link its build to ${commitUrl(info.commit)}`);
		}
	}
	await writeFile(join(options.out, "version.json"), `${JSON.stringify(versionFile(built, info))}
`);
	console.log(`web: ${options.out} (landing page at /, docs at /docs/, build ${built}, AOT ${info.version}, commit ${info.commit ?? "unknown"})`);
}

try {
	await main();
} catch (error) {
	console.error(error instanceof Error ? error.message : String(error));
	process.exitCode = 1;
}
