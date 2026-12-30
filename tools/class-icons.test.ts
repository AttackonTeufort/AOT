// Every robot icon in AOT's own popfiles is one TF2 ships, so no wave panel
// shows a missing-texture icon (ctf_2fort_adv_overclock did, 9 Dec 2026).
//
//   bun test tools

import { describe, expect, test } from "bun:test";
import { readdirSync, readFileSync } from "node:fs";
import { join } from "node:path";

import { nonStockClassIcons, templateIconsMissing } from "./class-icons";

const POPULATION = join(import.meta.dir, "..", "scripts", "population");

describe("nonStockClassIcons", () => {
	test("finds names TF2 does not ship, quoted or not, in any case", () => {
		const text = 'TFBot\n{\n\tClassIcon demo_spammer\n\t"classicon" "Soldier_Buff"\n\tClassIcon\tmedic_battery // note\n}';
		expect(nonStockClassIcons(text)).toEqual(["demo_spammer", "medic_battery"]);
	});

	test("skips icons in comments", () => {
		expect(nonStockClassIcons("// ClassIcon demo_spammer\nClassIcon heavy")).toEqual([]);
	});
});

describe("templateIconsMissing", () => {
	test("finds a robot that takes a missing icon from TF2's template", () => {
		expect(templateIconsMissing('W { TFBot { Template T_TFBot_Scout_SunStick Name "Sun" } }')).toEqual(["scout_sunstick"]);
		expect(templateIconsMissing("W { TFBot { Template T_TFBot_Scout_SunStick ClassIcon scout_bat } }")).toEqual([]);
	});
});

describe("AOT popfiles", () => {
	const files = readdirSync(POPULATION).filter((name) => name.endsWith(".pop"));

	test("are there to check", () => {
		expect(files.length).toBeGreaterThan(0);
	});

	for (const name of files) {
		test(`${name} uses only icons TF2 ships`, () => {
			const text = readFileSync(join(POPULATION, name), "latin1");
			expect(nonStockClassIcons(text)).toEqual([]);
			expect(templateIconsMissing(text)).toEqual([]);
		});
	}
});
