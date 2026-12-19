import { expect, test } from "bun:test";

import { NAV_REFUSED, navBuildProblems, readNavBuilds } from "./host-check-nav";

const during = (fields: string) => `[HOSTCHECK] NAVJOIN map=koth_harvest_final building=1 ${fields}`;
const after = (fields: string) => `[HOSTCHECK] NAVJOIN map=koth_harvest_final building=0 ${fields}`;
const done = "[HOSTCHECK] NAV map=koth_harvest_final seconds=37";
const one = (...lines: string[]) => readNavBuilds(lines.join("\r\n")).get("koth_harvest_final");

test("reads the build, the join during it and after it", () => {
	const build = one(during(`allowed=0 cheats=1 msg=${NAV_REFUSED}`), done, after("allowed=1 cheats=0 msg="));
	expect(build).toEqual({
		after: { allowed: 1, cheats: 0, message: "" },
		during: { allowed: 0, cheats: 1, message: NAV_REFUSED },
		seconds: 37,
	});
	expect(navBuildProblems(build!)).toEqual([]);
});

test("a run without a build reports nothing", () => {
	expect(readNavBuilds("[HOSTCHECK] RESULT map=pl_upward active=1").size).toBe(0);
});

test("a build still running needs only the refusal", () => {
	expect(navBuildProblems(one(during(`allowed=0 cheats=1 msg=${NAV_REFUSED}`))!)).toEqual([]);
});

test("a player let in during the build, a wrong message or AOT not asked fail", () => {
	expect(navBuildProblems(one(during("allowed=1 cheats=1 msg="))!)).toEqual(["a player could join during the build, with sv_cheats 1"]);
	expect(navBuildProblems(one(during("allowed=0 cheats=1 msg=Go away"))!)).toEqual(['the refused player saw "Go away"']);
	expect(navBuildProblems(one(during("allowed=-1 cheats=1 msg="))!)).toEqual(["AOT's OnClientConnect could not be asked during the build"]);
	expect(navBuildProblems(one(done)!)).toEqual(["no join was asked while the mesh was made", "no join was asked after the map loaded again"]);
});

test("after the build players get in, with sv_cheats back to 0", () => {
	const refused = `allowed=0 cheats=1 msg=${NAV_REFUSED}`;
	expect(navBuildProblems(one(during(refused), done, after(`allowed=0 cheats=0 msg=${NAV_REFUSED}`))!)).toEqual(["players were still refused after the map loaded again"]);
	expect(navBuildProblems(one(during(refused), done, after("allowed=1 cheats=1 msg="))!)).toEqual(["sv_cheats was 1 when players could join again"]);
});
