import { expect, test } from "bun:test";

import { iconProblems, iconSummary, readWaveIcons } from "./host-check-icons";

const line = (wave: number, icons: string, of = 2) =>
	`[HOSTCHECK] ICONS map=ctf_2fort mission=ctf_2fort_adv_overclock wave=${wave} of=${of} icons=${icons}`;

test("reads each wave of each map from the console", () => {
	const log = [
		"L 12/10/2026 - 09:00:00: noise",
		line(1, "scout,demo_giant"),
		line(2, "heavy,sentry_buster"),
		"[HOSTCHECK] ICONS map=pl_upward mission=pl_upward_int_rails wave=1 of=1 icons=tank",
	].join("\r\n");
	const found = readWaveIcons(log);
	expect([...found.keys()]).toEqual(["ctf_2fort", "pl_upward"]);
	expect(found.get("ctf_2fort")).toEqual([
		{ icons: ["scout", "demo_giant"], mission: "ctf_2fort_adv_overclock", of: 2, wave: 1 },
		{ icons: ["heavy", "sentry_buster"], mission: "ctf_2fort_adv_overclock", of: 2, wave: 2 },
	]);
});

test("a mission of TF2's own icons has no problem", () => {
	const waves = readWaveIcons([line(1, "scout,Demo_Giant"), line(2, "heavy")].join("\n")).get("ctf_2fort");
	expect(iconProblems(waves)).toEqual([]);
	expect(iconSummary(waves ?? [])).toBe("2 waves of ctf_2fort_adv_overclock, 3 robot icons, all of them TF2's own");
});

test("names an icon TF2 does not ship, once a wave", () => {
	const waves = readWaveIcons([line(1, "demo_spammer,scout,demo_spammer"), line(2, "heavy")].join("\n")).get("ctf_2fort");
	expect(iconProblems(waves)).toEqual(["wave 1 sends demo_spammer, which TF2 does not ship"]);
});

test("a wave that was not reached or is empty is a problem, and so is no report", () => {
	const waves = readWaveIcons([line(1, "scout", 3), line(1, "scout", 3), line(3, "", 3)].join("\n")).get("ctf_2fort");
	expect(iconProblems(waves)).toEqual(["wave 2 of 3 was not reached", "wave 3 sends no robot icon"]);
	expect(iconProblems(undefined)).toEqual(["no report on the wave icons"]);
});
