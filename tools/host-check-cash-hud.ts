// The host check's BLU credits part: TF2 draws its credits panel for RED
// only, so AOT writes a BLU human's money on screen itself (blu_hud.inc).
// Reads the [HOSTCHECK] CASHHUD line of the check plugin
// (tests/aot_host_check/cash_hud.inc): on BLU the stand-in must have been
// shown its money, and the last amount must be its money now; on RED, where
// TF2's own panel shows, AOT must show nothing.

export type CashHud = {
	changes: number;
	currency: number;
	hud: number;
	side: number;
};

const BLU = 3;

/** Each map's last report, by map. */
export function readCashHud(log: string): Map<string, CashHud> {
	const found = new Map<string, CashHud>();
	const pattern = /\[HOSTCHECK\] CASHHUD map=(\S+) side=(\d+) changes=(\d+) hud=(-?\d+) currency=(-?\d+)/g;
	for (const match of log.matchAll(pattern)) {
		const [side, changes, hud, currency] = match.slice(2).map(Number);
		found.set(match[1] as string, { changes: changes ?? 0, currency: currency ?? -1, hud: hud ?? -1, side: side ?? 0 });
	}
	return found;
}

/** What is wrong with a map's BLU credits; empty when they are fine. */
export function cashHudProblems(report: CashHud | undefined): string[] {
	if (report === undefined) return ["no report on the BLU credits"];
	if (report.side !== BLU) return report.changes > 0 ? [`AOT wrote credits on a RED human's screen ${report.changes} times`] : [];
	if (report.changes === 0) return ["a BLU human was never shown their credits"];
	if (report.hud !== report.currency) return [`a BLU human was last shown $${report.hud}, but has $${report.currency}`];
	return [];
}

/** One line for a map whose BLU credits are fine. */
export function cashHudSummary(report: CashHud): string {
	return report.side === BLU
		? `a BLU human sees their $${report.currency} at the bottom left`
		: "humans on RED, TF2's own panel shows; AOT writes nothing";
}
