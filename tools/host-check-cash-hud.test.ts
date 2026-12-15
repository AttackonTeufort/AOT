import { expect, test } from "bun:test";

import { cashHudProblems, cashHudSummary, readCashHud } from "./host-check-cash-hud";

const line = (map: string, fields: string) => `[HOSTCHECK] CASHHUD map=${map} ${fields}`;

test("reads each map's report, the last line winning", () => {
	const log = [
		"L 12/15/2026 - 09:00:00: noise",
		line("ctf_2fort", "side=3 changes=0 hud=-1 currency=0 ok=0"),
		line("ctf_2fort", "side=3 changes=2 hud=1500 currency=1500 ok=1"),
		line("pl_upward", "side=2 changes=0 hud=-1 currency=400 ok=1"),
	].join("\r\n");
	const found = readCashHud(log);
	expect([...found.keys()]).toEqual(["ctf_2fort", "pl_upward"]);
	expect(found.get("ctf_2fort")).toEqual({ changes: 2, currency: 1500, hud: 1500, side: 3 });
});

test("BLU shown its money now passes; RED with nothing written passes", () => {
	const blu = readCashHud(line("ctf_2fort", "side=3 changes=2 hud=1500 currency=1500 ok=1")).get("ctf_2fort");
	const red = readCashHud(line("pl_upward", "side=2 changes=0 hud=-1 currency=400 ok=1")).get("pl_upward");
	expect(cashHudProblems(blu)).toEqual([]);
	expect(cashHudProblems(red)).toEqual([]);
	expect(cashHudSummary(blu!)).toBe("a BLU human sees their $1500 at the bottom left");
});

test("BLU never shown, BLU shown a stale amount, RED shown anything, and no report all fail", () => {
	expect(cashHudProblems(readCashHud(line("a", "side=3 changes=0 hud=-1 currency=1500 ok=0")).get("a"))).toEqual([
		"a BLU human was never shown their credits",
	]);
	expect(cashHudProblems(readCashHud(line("a", "side=3 changes=1 hud=1500 currency=1600 ok=0")).get("a"))).toEqual([
		"a BLU human was last shown $1500, but has $1600",
	]);
	expect(cashHudProblems(readCashHud(line("a", "side=2 changes=1 hud=400 currency=400 ok=0")).get("a"))).toEqual([
		"AOT wrote credits on a RED human's screen 1 times",
	]);
	expect(cashHudProblems(undefined)).toEqual(["no report on the BLU credits"]);
});
