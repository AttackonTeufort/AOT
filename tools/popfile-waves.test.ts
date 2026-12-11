import { expect, test } from "bun:test";

import { block, get, type Kv, parseKv } from "./popfile-kv";
import { waitIssues, waitProblems } from "./popfile-waves";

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

test("a wait on a missing name and a stuck Support WaveSpawn are only notes", () => {
	const support = spawn(`\t\t\tName "sup"\n\t\t\tSupport 1`);
	const waitingSupport = spawn(`\t\t\tName "sup2"\n\t\t\tSupport 1\n\t\t\tWaitForAllDead "sup"`);
	const issues = waitIssues(schedule([support, waitingSupport, spawn(`\t\t\tWaitForAllDead "nobody"`)].join("\n")));
	expect(issues.locks).toEqual([]);
	expect(issues.notes).toHaveLength(2);
	expect(waitProblems(schedule([support, waitingSupport].join("\n")))).toEqual([]);
});
