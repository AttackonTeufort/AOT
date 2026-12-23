import { expect, test } from "bun:test";

import { readParts, reportParts } from "./host-check-parts";

const POINTS = "[HOSTCHECK] PART map=cppl_gavle wave=1 carts=0 points=2 standing=2 hud=2 tanks=0 ok=1";
const CART = "[HOSTCHECK] PART map=cppl_gavle wave=2 carts=1 points=3 standing=0 hud=3 tanks=1 ok=1";

test("reads every wave of a mixed map", () => {
	const parts = readParts(`${POINTS}\r\n${CART}\r\n`).get("cppl_gavle") ?? [];
	expect(parts.map((part) => [part.wave, part.carts, part.hud])).toEqual([
		[1, 0, 2],
		[2, 1, 3],
	]);
});

test("fails a wave that showed the other part", () => {
	expect(reportParts(`${POINTS}\n${CART}`)).toBe(true);
	expect(reportParts(`${POINTS.replace("hud=2 tanks=0 ok=1", "hud=3 tanks=0 ok=0")}\n${CART}`)).toBe(false);
	expect(reportParts("")).toBe(true);
});
