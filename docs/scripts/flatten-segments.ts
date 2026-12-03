/*
 * next build writes each page's prefetch data as a folder:
 *   out/install/__next.$oc$slug/__PAGE__.txt
 * but the browser asks for it as one file name, with dots:
 *   out/install/__next.$oc$slug.__PAGE__.txt
 * Next's own server maps one to the other. A plain static host does not, so
 * every link hover would 404. This copies each file to the name the browser
 * asks for. Run after next build (see package.json).
 */
import { copyFileSync, existsSync, readdirSync, statSync } from "node:fs";
import { join } from "node:path";

const out = join(import.meta.dirname, "..", "out");
if (!existsSync(out)) {
	console.error("flatten-segments: no out/ folder. Run next build first.");
	process.exit(1);
}

let copied = 0;

/** Copies every file under a __next.<segment> folder next to that folder. */
function flatten(route: string, folder: string, prefix: string) {
	for (const name of readdirSync(folder)) {
		const path = join(folder, name);
		if (statSync(path).isDirectory()) {
			flatten(route, path, `${prefix}.${name}`);
		} else {
			copyFileSync(path, join(route, `${prefix}.${name}`));
			copied += 1;
		}
	}
}

function walk(dir: string) {
	for (const name of readdirSync(dir)) {
		const path = join(dir, name);
		if (!statSync(path).isDirectory()) {
			continue;
		}
		if (name.startsWith("__next.")) {
			flatten(dir, path, name);
		} else if (name !== "_next" && name !== "assets") {
			walk(path);
		}
	}
}

walk(out);
console.log(`flatten-segments: ${copied} prefetch files copied`);
