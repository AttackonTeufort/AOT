import { expect, test } from "bun:test";

import { readWons, reportWons, withoutObjective, wonProblems, wonSummary } from "./host-check-won";

const good =
	"by=robots did=none finish=done how=put_back stage=0 alive=1 rounds=0 respawns=0 building=1 doors=0 rooms=0 points=0 wave2=1 again=1 walked=900";
const read = (fields: string) => readWons(`x\n[HOSTCHECK] WON map=koth_viaduct ${fields}\r\n`).get("koth_viaduct") as ReadonlyMap<string, string>;

test("a won wave that restarts nothing passes", () => {
	expect(wonProblems(read(good))).toEqual([]);
	expect(wonSummary(read(good))).toBe("won by the clock; no round restart, no respawn, buildings kept; played again in wave 2");
	expect(wonSummary(read(good.replace("by=robots did=none", "by=objective did=hill")))).toStartWith("won by its objective (hill);");
	expect(wonSummary(read(good.replace("finish=done", "finish=robots")))).toStartWith("won by killing the robots;");
});

test("a restart, a respawn or a lost building fails", () => {
	expect(wonProblems(read(good.replace("finish=done", "finish=restart").replace("rounds=0", "rounds=1")))).toEqual([
		"AOT restarted the round to end the wave (the log says why)",
		"the round started 1 times between the waves",
	]);
	expect(wonProblems(read(good.replace("how=put_back", "how=restart")))).toEqual(["AOT restarted the round to put the map back (the log says why)"]);
	expect(wonProblems(read(good.replace("respawns=0", "respawns=1").replace("building=1", "building=0")))).toEqual([
		"a living player was respawned",
		"a building was lost",
	]);
});

test("the next wave has to begin, on the same map, with its objective", () => {
	expect(wonProblems(read(good.replace("wave2=1", "wave2=0")))).toEqual(["wave 2 did not begin after wave 1 was won"]);
	expect(wonProblems(read(good.replace("points=0", "points=1").replace("again=1", "again=0")))).toEqual([
		"1 points were not as in wave 1",
		"the objective could not be played again in wave 2",
	]);
	expect(wonProblems(read(good.replace("again=1", "again=-1")))).toEqual([]);
});

// cp_cloak in run 51553868300: one neutral point, no base point of RED's.
test("a cp_ or plr_ map without an objective for BLU's humans fails", () => {
	const play =
		"[HOSTCHECK] PLAY map=cp_cloak kind=other captured=0 cart=0 gates=0 won=1 wave2=1 filler=0 robots=2 humans=3 killed=189 attack=1 did=none attack_won=0 next=-1\r\n";
	expect(withoutObjective(play)).toEqual(["cp_cloak"]);
	expect(withoutObjective(play.replace("attack=1", "attack=0"))).toEqual([]);
	expect(withoutObjective(play.replace("cp_cloak", "plr_yuno_rc1"))).toEqual(["plr_yuno_rc1"]);
	expect(withoutObjective(play.replace("cp_cloak", "vsh_skirmish"))).toEqual([]);
	// Not even with a wave 2 that killing the robots won.
	const won = `[HOSTCHECK] WON map=cp_cloak ${good}\r\n`;
	expect(reportWons(play + won)).toBe(false);
	expect(reportWons(play.replace("did=none", "did=point") + won.replace("by=robots did=none", "by=objective did=point"))).toBe(true);
});

test("another stage and a listed map may restart", () => {
	const restart = good.replace("rounds=0", "rounds=1").replace("building=1", "building=0").replace("how=put_back", "how=restart");
	expect(wonProblems(read(restart.replace("stage=0", "stage=1")))).toEqual([]);
	expect(wonProblems(read(good.replace("stage=0", "stage=1").replace("doors=0 rooms=0", "doors=5 rooms=2")))).toEqual([]);
	expect(wonProblems(read(restart), "pl_frontier_final")).toEqual([]);
	expect(wonSummary(read(restart), "pl_frontier_final")).toContain("this map keeps the round restart");
});
