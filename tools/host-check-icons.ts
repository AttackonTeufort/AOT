// The host check's wave panel part: reads the robot icons a real TF2 server
// sent for each wave ([HOSTCHECK] ICONS lines of the check plugin,
// tests/aot_host_check/wave_icons.inc) and names the ones TF2 does not ship.
// tools/class-icons.ts checks the same on the popfile text; this is what the
// game made of it, templates and class defaults included.

import { STOCK_CLASS_ICONS } from "./class-icons";

export type WaveIcons = { icons: string[]; mission: string; of: number; wave: number };

/** Each map's waves, in the order the server printed them. */
export function readWaveIcons(log: string): Map<string, WaveIcons[]> {
	const found = new Map<string, WaveIcons[]>();
	const pattern = /\[HOSTCHECK\] ICONS map=(\S+) mission=(\S*) wave=(\d+) of=(\d+) icons=(\S*)/g;
	for (const match of log.matchAll(pattern)) {
		const map = match[1] as string;
		const waves = found.get(map) ?? [];
		waves.push({
			icons: (match[5] ?? "").split(",").filter(Boolean),
			mission: match[2] ?? "",
			of: Number(match[4]),
			wave: Number(match[3]),
		});
		found.set(map, waves);
	}
	return found;
}

/** What is wrong with a map's wave icons; empty when every wave was read and draws. */
export function iconProblems(waves: readonly WaveIcons[] | undefined): string[] {
	if (waves === undefined || waves.length === 0) {
		return ["no report on the wave icons"];
	}
	const problems: string[] = [];
	const total = waves[0]?.of ?? 0;
	for (let wave = 1; wave <= total; wave += 1) {
		const read = waves.find((entry) => entry.wave === wave);
		if (read === undefined) {
			problems.push(`wave ${wave} of ${total} was not reached`);
			continue;
		}
		if (read.icons.length === 0) {
			problems.push(`wave ${wave} sends no robot icon`);
		}
		const unknown = [...new Set(read.icons.filter((icon) => !STOCK_CLASS_ICONS.has(icon.toLowerCase())))];
		if (unknown.length > 0) {
			problems.push(`wave ${wave} sends ${unknown.join(", ")}, which TF2 does not ship`);
		}
	}
	return problems;
}

/** One line for a map whose icons all draw. */
export function iconSummary(waves: readonly WaveIcons[]): string {
	const names = new Set(waves.flatMap((wave) => wave.icons.map((icon) => icon.toLowerCase())));
	return `${waves[0]?.of} waves of ${waves[0]?.mission}, ${names.size} robot icons, all of them TF2's own`;
}
