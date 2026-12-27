import { expect, test } from "bun:test";

import { filesNamed, filesOfMissions, knownFiles, missingFiles } from "./popfile-files";

test("models, materials and sounds are read from a population file", () => {
	const text = [
		'"custom projectile model" "models\\Props_Halloween\\pumpkin_explode.mdl"',
		'Sound "Ambient/alarms/train_horn_distant1.wav" // was ambient/old.wav',
		"// Sound misc/left_out.mp3",
		'Param "sound/misc/boo.mp3"',
		'Material "models/bots/red.vmt"',
	].join("\r\n");
	expect(filesNamed(text)).toEqual([
		"materials/models/bots/red.vmt",
		"models/props_halloween/pumpkin_explode.mdl",
		"sound/ambient/alarms/train_horn_distant1.wav",
		"sound/misc/boo.mp3",
	]);
});

test("a file TF2 does not have is found", () => {
	const text = '"custom projectile model" "models/props_halloween/pumpkin_explode_dynamic.mdl"';
	expect(missingFiles(text)).toEqual(["models/props_halloween/pumpkin_explode_dynamic.mdl"]);
	expect(missingFiles(text.replace("_dynamic", ""))).toEqual([]);
});

test("TF2 has every model and sound AOT's missions name", () => {
	const named = [...filesOfMissions()];
	expect(named.length).toBeGreaterThan(100);
	expect(named.filter(([name]) => !knownFiles().has(name))).toEqual([]);
});
