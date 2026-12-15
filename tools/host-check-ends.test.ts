import { expect, test } from "bun:test";

import { endsProblems, readEnds } from "./host-check-ends";

const GOOD =
	"[HOSTCHECK] ENDS map=pl_upward clock_set=20 clock_ran=20.5 clock_failed=1 clock_won=0 clock_wave=1/1 last=7 last_lost=0 last_won=1 mission=1 next=0 did=cart ok=1";
const problems = (line: string) => endsProblems(readEnds(line).get("pl_upward") ?? new Map());

test("a lost clock and a won mission have no problems", () => {
	expect(problems(`${GOOD}\r\n`)).toEqual([]);
});

test("says which end went wrong", () => {
	expect(problems(GOOD.replace("clock_ran=20.5 clock_failed=1", "clock_ran=-1.0 clock_failed=0"))).toHaveLength(2);
	expect(problems(GOOD.replace("clock_wave=1/1", "clock_wave=1/2"))).toEqual(["out of time: wave 1 came back as wave 2"]);
	expect(problems(GOOD.replace("mission=1 next=0", "mission=2 next=7"))).toEqual(["mvm_mission_complete fired 2 times, not once", "after the last wave AOT went on to wave 7"]);
});
