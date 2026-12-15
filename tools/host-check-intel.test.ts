import { expect, test } from "bun:test";

import { intelProblems, intelSummary, readIntel } from "./host-check-intel";

const line = (map: string, fields: string) => `[HOSTCHECK] INTEL map=${map} ${fields}`;
const one = (fields: string) => readIntel(line("ctf_2fort", fields)).get("ctf_2fort");

test("reads each map's report, the last line winning", () => {
	const found = readIntel(
		[
			line("ctf_2fort", "flags=2 carried=0.0 missed=0.0 shown=9.0 flag=unnamed/3"),
			line("ctf_2fort", "flags=2 carried=12.5 missed=0.1 shown=0.1 flag=unnamed/2"),
			line("pl_upward", "flags=1 carried=0.0 missed=0.0 shown=0.0 flag=-"),
		].join("\r\n")
	);
	expect([...found.keys()]).toEqual(["ctf_2fort", "pl_upward"]);
	expect(found.get("ctf_2fort")).toEqual({ carried: 12.5, flag: "unnamed/2", flags: 2, missed: 0.1, shown: 0.1 });
});

test("a loose intel kept from players and a carried one shown pass", () => {
	const carried = one("flags=2 carried=12.5 missed=0.1 shown=0.1 flag=unnamed/2");
	const marker = one("flags=1 carried=0.0 missed=0.0 shown=0.0 flag=-");
	expect(intelProblems(carried)).toEqual([]);
	expect(intelProblems(marker)).toEqual([]);
	expect(intelSummary(carried!)).toBe("2 flags at most, on the HUD only for the 12.5 s one was carried");
	expect(intelSummary(marker!)).toBe("1 flag at most, never on the HUD");
});

test("a loose intel shown, a carried one missing and no report all fail", () => {
	expect(intelProblems(one("flags=2 carried=0.0 missed=0.0 shown=61.0 flag=unnamed/3"))).toEqual([
		"unnamed/3 was on every player's HUD for 61 s with nobody carrying it",
	]);
	expect(intelProblems(one("flags=2 carried=9.0 missed=9.0 shown=0.0 flag=-"))).toEqual(["an intel players need (carried, or theirs to take) was missing from their HUD for 9 s"]);
	expect(intelProblems(undefined)).toEqual(["no report on the intel"]);
});
