import { expect, test } from "bun:test";

import { winVerdict } from "./win-check";

const MESH = "[WINCHECK] MESH areas=410 red_points=16 red_exits=48 blu_points=111 blu_exits=555\n";
const WIN = "[WINCHECK] WIN n=1 team=red wave=0 red=5 blu=4\n";

test("a server that stops after a win failed, with the counts of that win", () => {
	expect(winVerdict("AOT 1.5.7", "cp_a", { exit: "SIGSEGV", text: MESH + WIN })).toBe(
		"FAIL  cp_a, AOT 1.5.7: the server crashed (SIGSEGV) after win 1, RED's, with 5 RED and 4 BLU alive; the mesh has 410 areas, RED 16 spawn points and 48 listed exits, BLU 111 and 555"
	);
});

test("a server that reaches the end passed, one where nobody won or that never played says so", () => {
	const won = "[WINCHECK] WON n=1 team=red\n";
	expect(winVerdict("no AOT", "cp_a", { exit: null, text: `${WIN}${won}[WINCHECK] DONE map=cp_a asked=1 won=1\n` })).toStartWith("pass  cp_a, no AOT: ");
	expect(winVerdict("no AOT", "cp_a", { exit: null, text: `${WIN}[WINCHECK] DONE map=cp_a asked=1 won=0\n` })).toStartWith("none  ");
	expect(winVerdict("no AOT", "cp_a", { exit: "exit code 1", text: "" })).toStartWith("none  cp_a, no AOT: the server stopped (exit code 1) before the first win");
	expect(winVerdict("no AOT", "cp_a", { exit: null, text: WIN })).toStartWith("none  cp_a, no AOT: out of time");
});

test("with AOT, a list of exits longer than the mesh fails even when the server stays up", () => {
	const text = `${MESH}${WIN}[WINCHECK] WON n=1 team=red\n[WINCHECK] DONE map=cp_a asked=1 won=1\n`;
	expect(winVerdict("AOT", "cp_a", { exit: null, text })).toStartWith("FAIL  cp_a, AOT: the server stayed up, but TF2's list of exits (RED 48, BLU 555) was longer than its mesh of 410 areas");
	expect(winVerdict("no AOT", "cp_a", { exit: null, text })).toStartWith("pass  cp_a, no AOT: ");
});
