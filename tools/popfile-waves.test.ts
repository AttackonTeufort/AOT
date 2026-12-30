import { expect, test } from "bun:test";
import { readdirSync } from "node:fs";
import { join } from "node:path";

import { repoRoot } from "./aot-files";
import { block, get, type Kv, loadPopfile, parseKv } from "./popfile-kv";
import { extraSpawners, missingWaits, spawnLocks, waitIssues, waitProblems } from "./popfile-waves";

const schedule = (spawns: string): Kv => block(get(parseKv(`WaveSchedule\n{\n\tWave\n\t{\n${spawns}\n\t}\n}\n`).root, "WaveSchedule")) ?? [];
const spawn = (fields: string) => `\t\tWaveSpawn\n\t\t{\n${fields}\n\t\t\tTotalCount 4\n\t\t}`;

test("a WaveSpawn that waits on its own name locks the wave", () => {
	const issues = waitIssues(schedule([spawn(`\t\t\tName "w2d"\n\t\t\tWaitForAllDead "W2D"`)].join("\n")));
	expect(issues.locks).toHaveLength(1);
	expect(issues.locks[0]).toContain("its own Name");
	expect(issues.notes).toEqual([]);
});

test("waiting on unlimited Support robots locks the wave, limited Support does not", () => {
	const support = spawn(`\t\t\tName "sup"\n\t\t\tSupport 1`);
	const limited = spawn(`\t\t\tName "lim"\n\t\t\tSupport Limited`);
	const issues = waitIssues(schedule([support, limited, spawn(`\t\t\tWaitForAllDead "sup"`), spawn(`\t\t\tWaitForAllSpawned "lim"`)].join("\n")));
	expect(issues.locks).toHaveLength(1);
	expect(issues.locks[0]).toContain("Support WaveSpawn that never ends");
	expect(issues.notes).toEqual([]);
});

test("groups that wait on each other lock the wave, a group behind them is not named", () => {
	const first = spawn(`\t\t\tName "a"`);
	const giants = spawn(`\t\t\tName "giants"\n\t\t\tWaitForAllDead "tanks"`);
	const tanks = spawn(`\t\t\tName "tanks"\n\t\t\tWaitForAllDead "a"`);
	const lateTanks = spawn(`\t\t\tName "Tanks"\n\t\t\tWaitForAllSpawned "giants"`);
	const behind = spawn(`\t\t\tName "last"\n\t\t\tWaitForAllDead "giants"`);
	const locks = waitIssues(schedule([first, giants, tanks, lateTanks, behind].join("\n"))).locks;
	expect(locks).toHaveLength(2);
	expect(locks[0]).toContain('"giants": WaitForAllDead "tanks" waits for');
	expect(locks[1]).toContain('"tanks": WaitForAllSpawned "giants" waits for');
	expect(waitProblems(schedule([first, giants, tanks, behind].join("\n")))).toEqual([]);
});

test("a wait on a missing name and a stuck Support WaveSpawn are only notes", () => {
	const support = spawn(`\t\t\tName "sup"\n\t\t\tSupport 1`);
	const waitingSupport = spawn(`\t\t\tName "sup2"\n\t\t\tSupport 1\n\t\t\tWaitForAllDead "sup"`);
	const issues = waitIssues(schedule([support, waitingSupport, spawn(`\t\t\tWaitForAllDead "nobody"`)].join("\n")));
	expect(issues.locks).toEqual([]);
	expect(issues.notes).toHaveLength(2);
	expect(waitProblems(schedule([support, waitingSupport].join("\n")))).toEqual([]);
});

test("a group that can never come locks the wave", () => {
	const robots = (count: number) => Array.from({ length: count }, () => "\t\t\t\tTFBot { Class Scout }").join("\n");
	const locks = (fields: string) => spawnLocks(schedule(spawn(fields)));
	expect(locks("\t\t\tSpawnCount 4\n\t\t\tMaxActive 3")).toEqual(['wave 1, WaveSpawn without a Name: SpawnCount 4 is more than MaxActive 3, so it never sends a robot']);
	expect(locks("\t\t\tSpawnCount 23")[0]).toContain("more than the 22 robots");
	expect(locks(`\t\t\tSquad\n\t\t\t{\n${robots(23)}\n\t\t\t}`)[0]).toContain("Squad of 23");
	// The last value counts, and Support never holds a wave up.
	expect(locks("\t\t\tMaxActive 2\n\t\t\tSpawnCount 4\n\t\t\tMaxActive 8")).toEqual([]);
	expect(locks("\t\t\tSupport 1\n\t\t\tSpawnCount 4\n\t\t\tMaxActive 3")).toEqual([]);
	// TotalCount 4 in threes: TF2 sends two more, and the wave ends.
	expect(locks("\t\t\tSpawnCount 3\n\t\t\tMaxActive 6")).toEqual([]);
	expect(locks(`\t\t\tSpawnCount 22\n\t\t\tRandomChoice\n\t\t\t{\n\t\t\t\tSquad\n\t\t\t\t{\n${robots(22)}\n\t\t\t\t}\n\t\t\t}`)).toEqual([]);
});

test("a wait on a name no group of the wave has is found, but not for Support", () => {
	const support = spawn(`\t\t\tWaitForAllDead "gone"\n\t\t\tSupport 1`);
	const boss = spawn(`\t\t\tName "boss"\n\t\t\tWaitForAllDead "GIANTS"\n\t\t\tWaitForAllSpawned "w1c"`);
	expect(missingWaits(schedule([spawn(`\t\t\tName "giants"`), support, boss, boss].join("\n")))).toEqual(['wave 1: "w1c"']);
});

test("a group with more than one spawner is found", () => {
	const robot = "\t\t\tTFBot { Class Scout }";
	expect(extraSpawners(schedule(spawn(`\t\t\tName "a"\n${robot}\n${robot}`)))).toEqual(['wave 1: "a" has 2 spawners, and TF2 keeps the last']);
	expect(extraSpawners(schedule(spawn(`\t\t\tSquad\n\t\t\t{\n${robot}\n${robot}\n\t\t\t}`)))).toEqual([]);
});

/** What a check finds in every mission AOT ships, by file. */
function inMissions(check: (schedule: Kv) => string[]): string[] {
	const folder = join(repoRoot, "scripts/population");
	const files = readdirSync(folder).filter((name) => name.endsWith(".pop")).sort();
	expect(files.length).toBeGreaterThan(100);
	return files.flatMap((file) => check(loadPopfile([folder], file, new Map(), new Set()).schedule).map((found) => `${file} ${found}`));
}

test("no wave of AOT's missions has a group that can never come", () => {
	expect(inMissions(spawnLocks)).toEqual([]);
});

test("no group of AOT's missions has robots TF2 leaves out", () => {
	expect(inMissions(extraSpawners)).toEqual([]);
});

test("AOT's missions wait only for groups they have", () => {
	// These come at the right time all the same: they also wait for a group that
	// is there, or are the first of their wave.
	expect(inMissions(missingWaits)).toEqual([
		'adv_666_hell_overdrive.pop wave 1: "wave57"',
		'adv_gamblers_gambit.pop wave 1: "w1_s2d"',
		'adv_mannstorm.pop wave 5: "5a"',
		'adv_mineral_masher.pop wave 1: "wave1a2"',
		'int_steel_skyline.pop wave 5: "w1_01_a"',
		'int_turbulence_tumult.pop wave 3: "w3_giant_scout_showoff2"',
	]);
});
