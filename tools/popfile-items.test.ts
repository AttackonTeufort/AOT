import { expect, test } from "bun:test";
import { readdirSync, readFileSync } from "node:fs";
import { join } from "node:path";

import { repoRoot } from "./aot-files";
import { itemsNamed, itemsOfGame, itemsOfMissions, knownItems, namelessChanges, unwornUpgrades } from "./popfile-items";

const mission = (item: string, change: string) => `WaveSchedule
{
	Templates
	{
		T_Boss
		{
			Item ${item} // Item "Left Out"
			ItemAttributes
			{
				${change}
				"damage bonus" 5
			}
		}
	}
}`;

test("the items a mission gives and changes are read, quoted or not", () => {
	expect(itemsNamed(mission('"The Crone\'s Dome"', "ItemName TF_WEAPON_BOTTLE"))).toEqual(["tf_weapon_bottle", "the crone's dome"]);
});

test("a name of several words without quotes is not the item it means", () => {
	const text = mission('"blood botkiller rocket launcher mk.i"', "ItemName blood botkiller rocket launcher mk.i");
	expect(itemsNamed(text).filter((name) => !knownItems().has(name))).toEqual(["blood"]);
});

test("a change that names no item is found", () => {
	expect(namelessChanges(mission("Graybanns", ""))).toBe(1);
	expect(namelessChanges(mission("Graybanns", "ItemName Graybanns"))).toBe(0);
});

test("the names of TF2's items are read from its own file", () => {
	const game = '"items_game"\n{\n"prefabs" { "hat" { "name" "No Item" } }\n"items"\n{\n"1" { "name" "TF_WEAPON_BOTTLE" }\n"920" { "name" "The Crone\'s Dome" }\n}\n}';
	expect([...itemsOfGame(game)]).toEqual(["tf_weapon_bottle", "the crone's dome"]);
});

test("TF2 has every item AOT's missions name", () => {
	const named = [...itemsOfMissions()];
	expect(named.length).toBeGreaterThan(100);
	expect(named.filter(([name]) => !knownItems().has(name))).toEqual([]);
});

test("every weapon change in AOT's missions says which weapon", () => {
	const folder = join(repoRoot, "scripts/population");
	const files = readdirSync(folder).filter((name) => /\.pop$/i.test(name));
	expect(files.filter((name) => namelessChanges(readFileSync(join(folder, name), "utf8")) > 0)).toEqual([]);
});

test("a change to an upgradeable weapon the robot does not carry is found", () => {
	const gun = '"Upgradeable TF_WEAPON_BOTTLE"';
	expect(unwornUpgrades(mission("Graybanns", `ItemName ${gun}`))).toEqual(["upgradeable tf_weapon_bottle"]);
	expect(unwornUpgrades(mission(gun, `ItemName ${gun}`))).toEqual([]);
	const robot = `TFBot { Template t_boss ItemAttributes { ItemName ${gun} "damage bonus" 2 } }`;
	expect(unwornUpgrades(`W { Templates { T_Boss { Item ${gun} } } ${robot} }`)).toEqual([]);
	expect(unwornUpgrades(`W { Templates { T_Boss { Item Graybanns } } ${robot} }`)).toEqual(["upgradeable tf_weapon_bottle"]);
});

test("every upgradeable weapon AOT's missions change is one the robot carries", () => {
	const folder = join(repoRoot, "scripts/population");
	const files = readdirSync(folder).filter((name) => /\.pop$/i.test(name));
	expect(files.filter((name) => unwornUpgrades(readFileSync(join(folder, name), "utf8")).length > 0)).toEqual([]);
});
