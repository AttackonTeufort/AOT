import { describe, expect, test } from "bun:test";
import { existsSync, readFileSync } from "node:fs";
import { join } from "node:path";

import { LOSE_MAPS } from "../site/src/components/aot-site/aot-war-facts";

const root = join(import.meta.dir, "..");

// Files the pages ask for by a fixed path. Each one missing is a 404 on
// aot.titan.tf (#61, #63).
describe("files the site asks for", () => {
	test.each(Object.values(LOSE_MAPS))("ways-to-lose card picture for %s", (map) => {
		expect(existsSync(join(root, "site/public/maps/large", `${map}.webp`))).toBe(true);
	});

	test.each(["site/public/favicon.ico", "docs/public/favicon.ico"])("%s is an icon", (path) => {
		const file = readFileSync(join(root, path));
		// ICONDIR: reserved 0, type 1 (icon), at least one image.
		expect(file.readUInt16LE(0)).toBe(0);
		expect(file.readUInt16LE(2)).toBe(1);
		expect(file.readUInt16LE(4)).toBeGreaterThan(0);
	});
});
