// Makes the plugin API's OpenAPI file from the include files, the one source
// of the API reference pages (src/lib/openapi.ts):
//
//   bun scripts/plugin-api.ts                  writes public/openapi/aot-plugin-api.json
//   bun scripts/plugin-api.ts --samples <file> also writes every example as one plugin
//
// The docs' dev, build and typecheck scripts run it first. tools/ci.ts
// compiles the --samples plugin, so the examples keep building against aot.inc.
// It fails when a native, forward or stock lacks a description or an
// @param/@return line, or when content/docs/plugin-api.mdx leaves out one of
// the include's constants, so the reference stays complete.

import { mkdir, readFile, writeFile } from "node:fs/promises";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

import { type ParsedInclude, parseInclude, readHeaderComment } from "./plugin-api/parse";
import { samplesPlugin } from "./plugin-api/samples";
import { buildSpec } from "./plugin-api/spec";

const DOCS = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const INCLUDES = join(DOCS, "..", "addons", "sourcemod", "scripting", "include");
const FILES = ["aot.inc", "aot_popfiles.inc"];
const WRITTEN_PAGE = join(DOCS, "content", "docs", "plugin-api.mdx");
const SPEC_FILE = join(DOCS, "public", "openapi", "aot-plugin-api.json");
const REPO_URL = "https://github.com/AttackOnTeufort/AOT";

async function readApi(): Promise<{ api: ParsedInclude; header: string }> {
	const api: ParsedInclude = { constants: [], enums: [], symbols: [] };
	let header = "";
	for (const file of FILES) {
		const source = await readFile(join(INCLUDES, file), "utf8");
		const parsed = parseInclude(file, source);
		api.symbols.push(...parsed.symbols);
		api.enums.push(...parsed.enums);
		api.constants.push(...parsed.constants);
		if (file === "aot.inc") header = readHeaderComment(source);
	}
	return { api, header };
}

/** The constants have no page of their own: the written page lists them. */
async function checkConstants(api: ParsedInclude) {
	const page = await readFile(WRITTEN_PAGE, "utf8");
	const missing = api.constants.filter((constant) => !page.includes(constant.name)).map((constant) => constant.name);
	if (missing.length > 0) {
		throw new Error(`content/docs/plugin-api.mdx does not mention ${missing.join(", ")} (constants of the include files)`);
	}
}

async function main() {
	const args = process.argv.slice(2);
	const samplesAt = args.indexOf("--samples");
	const { api, header } = await readApi();
	if (api.symbols.length === 0) {
		throw new Error(`no natives, forwards or stocks found in ${INCLUDES}`);
	}
	await checkConstants(api);

	const apiLevel = api.constants.find((constant) => constant.name === "AOT_API_LEVEL")?.value;
	if (!apiLevel) {
		throw new Error("aot.inc has no AOT_API_LEVEL");
	}
	const spec = buildSpec(api, { apiLevel, description: header, repoUrl: REPO_URL });
	await mkdir(dirname(SPEC_FILE), { recursive: true });
	await writeFile(SPEC_FILE, `${JSON.stringify(spec, null, "\t")}\n`);
	const counts = ["native", "forward", "stock"].map(
		(kind) => `${api.symbols.filter((symbol) => symbol.kind === kind).length} ${kind}s`,
	);
	console.log(`plugin API: ${counts.join(", ")} -> public/openapi/aot-plugin-api.json`);

	if (samplesAt !== -1) {
		const target = args[samplesAt + 1];
		if (!target) {
			throw new Error("--samples needs a file");
		}
		await mkdir(dirname(resolve(target)), { recursive: true });
		await writeFile(resolve(target), samplesPlugin(api.symbols));
		console.log(`plugin API examples -> ${target}`);
	}
}

try {
	await main();
} catch (error) {
	console.error(error instanceof Error ? error.message : String(error));
	process.exitCode = 1;
}
