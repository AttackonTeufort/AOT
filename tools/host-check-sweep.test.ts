import { expect, test } from "bun:test";

import { complaint, menusOpened, readSweep, sweepLine } from "./host-check-sweep";

const begin = (mission: string) => `[HOSTCHECK] SWEEP-BEGIN map=ctf_2fort mission=${mission}`;
const line = (mission: string, result: string, waves: string, reason: string) =>
	`[HOSTCHECK] SWEEP map=ctf_2fort mission=${mission} result=${result} waves=${waves} reason=${reason}`;

test("the plugin's verdict is kept when the console stayed quiet", () => {
	const log = [begin("adv_a"), "L 12/11/2026 - 10:00:00: [aot.smx] AOT: ctf_2fort runs mission adv_a (file adv_a.pop)", line("adv_a", "pass", "7/7", "ok")].join("\n");
	expect(readSweep(log)).toEqual([{ expected: 7, map: "ctf_2fort", mission: "adv_a", reason: "ok", result: "pass", waves: 7 }]);
});

test("a complaint of TF2 between the two lines fails a mission the plugin passed", () => {
	const log = [begin("adv_a"), "Invalid Where argument 'spawnbot_left'", line("adv_a", "pass", "7/7", "ok"), begin("adv_b"), line("adv_b", "pass", "3/3", "ok")].join("\r\n");
	const [first, second] = readSweep(log);
	expect(first?.result).toBe("fail");
	expect(first?.reason).toContain("Invalid Where argument 'spawnbot_left'");
	// What was said for one mission is not held against the next.
	expect(second?.result).toBe("pass");
});

test("a failure keeps the plugin's reason, with what the console said after it", () => {
	const log = [begin("adv_a"), "Unknown Template 'T_TFBot_Nope'", line("adv_a", "fail", "0/7", "TF2 counts 0 waves, the catalogue 7")].join("\n");
	expect(readSweep(log)[0]?.reason).toBe("TF2 counts 0 waves, the catalogue 7; the console said: Unknown Template 'T_TFBot_Nope'");
});

test("the server's everyday lines are not complaints", () => {
	expect(complaint("Connection to Steam servers failed.")).toBeNull();
	expect(complaint("[HOSTCHECK] SWEEP map=x mission=y result=fail waves=0/1 reason=unknown")).toBeNull();
	expect(complaint("Failed to load sound \"vo/foo.wav\", file probably missing from disk/repository")).toBeNull();
	// What a mission load says on every map that is not an MvM map (seen on Azure).
	expect(complaint("Item Whitelist file 'item_whitelist.txt' could not be found. All items will be allowed.")).toBeNull();
	expect(complaint("Can't find bomb delivery zone.L 12/10/2026 - 18:57:11: [aot.smx] AOT: pl_badwater's game_round_win removed")).toBeNull();
	expect(complaint("WaveSpawnPopulator: Can't find target entity 'holograms_3way_relay' for InitWaveOutput")).toBeNull();
	expect(complaint("CPopulationManager: Could not read scripts/population/adv_x.pop")).not.toBeNull();
});

test("the lanes' line reads back the same", () => {
	const [entry] = readSweep([begin("adv_a"), line("adv_a", "fail", "5/7", "TF2 counts 5 waves, the catalogue 7")].join("\n"));
	expect(sweepLine(entry as NonNullable<typeof entry>)).toBe("SWEEP map=ctf_2fort mission=adv_a result=fail waves=5/7 reason=TF2 counts 5 waves, the catalogue 7");
});

test("a mission menu counts only when it has a mission to pick", () => {
	expect(menusOpened("[AOT] mission menu for a bot: 3 choices\n[AOT] mission menu for a bot: 0 choices\n[AOT] mission menu for a bot: 12 choices")).toBe(2);
});
