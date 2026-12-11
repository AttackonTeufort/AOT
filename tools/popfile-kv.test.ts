import { expect, test } from "bun:test";

import { keyProblems } from "./popfile-kv";

test("a key with no value before a block is a problem TF2 stops at", () => {
	const text = `WaveSchedule\n{\n\tWave\n\t{\n\t\tWaveSpawn\n\t\t{\n\t\t\tTotalCount 60\n\t\t\tTotalCurrency \n\t\t\tTFBot\n\t\t\t{\n\t\t\t\tClass Heavy\n\t\t\t}\n\t\t}\n\t}\n}\n`;
	expect(keyProblems(text)).toEqual(["line 8: TotalCurrency has no value, so TF2 stops reading the file there"]);
});

test("a key with no value before a closing brace is a problem", () => {
	expect(keyProblems(`WaveSpawn\n{\n\tTotalCount 4\n\tTotalCurrency\n}\n`)).toHaveLength(1);
});

test("a well-formed file with comments, quotes, conditionals and #base has no problem", () => {
	const text = `#base robot_giant.pop\n// a comment {\nWaveSchedule\n{\n\tStartingCurrency 400 // money\n\t"Name" "w1 { odd }"\n\tSound "x.wav" [$WIN32]\n\tWave\n\t{\n\t\tWaveSpawn { TotalCount 4 }\n\t}\n}\n`;
	expect(keyProblems(text)).toEqual([]);
});
