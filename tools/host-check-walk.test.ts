import { expect, test } from "bun:test";

import { readWalks, walkProblems } from "./host-check-walk";

const GOOD = [
	"[HOSTCHECK] WALKWAVE map=cp_dustbowl wave=1 try=1 points=0,1 base=1 timer=start_timer total=270 left=261 respawn=2/10 robots=12 far=0 blu=3 cart=-1 doors=4",
	"[HOSTCHECK] WALKRESPAWN map=cp_dustbowl wave=1 seconds=4",
	"[HOSTCHECK] WALKEND map=cp_dustbowl wave=1 try=1 end=won by=capture seconds=90 added=180",
	"[HOSTCHECK] WALKWAVE map=cp_dustbowl wave=2 try=1 points=2,3 base=3 timer=start_timer total=270 left=261 respawn=2/10 robots=12 far=0 blu=3 cart=-1 doors=4",
	"[HOSTCHECK] WALKEND map=cp_dustbowl wave=2 try=1 end=lost by=expired seconds=22 added=0",
	"[HOSTCHECK] WALKWAVE map=cp_dustbowl wave=2 try=2 points=2,3 base=3 timer=start_timer total=270 left=261 respawn=2/10 robots=12 far=0 blu=3 cart=-1 doors=4",
	"[HOSTCHECK] WALKEND map=cp_dustbowl wave=2 try=2 end=won by=capture seconds=90 added=180",
	"[HOSTCHECK] WALKDONE map=cp_dustbowl waves=2 of=2 stages=3 step=6",
].join("\r\n");
const TANK = "\n[HOSTCHECK] WALKTANK map=cp_dustbowl wave=2 team=3 start=40 health=9000 left=7500 robots_hit=1200 hitters=5 near=6 moved=3000 died=0";

const problems = (log: string) => {
	const walk = readWalks(log).get("cp_dustbowl");
	return walk ? walkProblems(walk) : ["no walk"];
};

test("a walk through the stages on the map's timer has no problems", () => {
	expect(problems(GOOD)).toEqual([]);
	expect(problems(GOOD + TANK)).toEqual([]);
	// The check kills them until the Tank comes.
	expect(problems(GOOD.replaceAll("=2,3 base=3 timer=start_timer total=270 left=261 respawn=2/10 robots=12", "=2,3 base=3 timer=start_timer total=270 left=261 respawn=2/10 robots=0") + TANK)).toEqual([]);
});

test("says what a wave missed", () => {
	expect(problems(GOOD.replace("timer=start_timer total=270 left=261", "timer=none total=0 left=0"))).toEqual(["wave 1 showed no timer"]);
	expect(problems(GOOD.replace("far=0", "far=7"))).toEqual(["wave 1: 7 of 12 robots spawned away from RED's spawn"]);
	expect(problems(GOOD.replace("robots=12", "robots=0"))).toEqual(["wave 1 had no robots in its first 10 s"]);
	expect(problems(GOOD.replace("seconds=4", "seconds=20"))).toEqual(["wave 1: a dead human waited 20 s (the map: 2/10)"]);
	expect(problems(GOOD.replace("end=lost", "end=won"))).toEqual(["wave 2 (expired) was won after 22 s, not lost"]);
	expect(problems(GOOD.replace("waves=2 of=2", "waves=1 of=2"))).toEqual(["1 of 2 waves were won"]);
});

test("a lost wave keeps its stage and a won one moves on", () => {
	expect(problems(GOOD.replace("try=2 points=2,3", "try=2 points=0,1"))).toEqual(["wave 2 had points 0,1, not stage 2's 2,3"]);
	expect(problems(GOOD.replaceAll("points=2,3", "points=0,1"))[0]).toBe("wave 2 played points 0,1 again, not stage 2");
});

test("a Tank is BLU's and the robots shoot at it", () => {
	expect(problems(GOOD + TANK.replace("team=3", "team=2"))).toEqual(["wave 2's Tank was on team 2, not BLU"]);
	expect(problems(GOOD + TANK.replace("robots_hit=1200", "robots_hit=0"))).toEqual(["no robot hurt wave 2's Tank"]);
});
