// The host check's look at the parts of a mixed map (#103): what each wave on
// a map with a cart was played on, control points or the cart, and that the
// players' screen showed that one (tests/aot_host_check/parts.inc).

type Part = { wave: number; carts: number; points: number; standing: number; hud: number; tanks: number; ok: boolean };

/** Each map's waves, by map, from its [HOSTCHECK] PART lines. */
export function readParts(log: string): Map<string, Part[]> {
	const found = new Map<string, Part[]>();
	for (const match of log.matchAll(/\[HOSTCHECK\] PART map=(\S+) wave=(\d+) carts=(\d+) points=(\d+) standing=(\d+) hud=(\d+) tanks=(\d+) ok=(\d)/g)) {
		const [wave, carts, points, standing, hud, tanks, ok] = match.slice(2).map(Number) as [number, number, number, number, number, number, number];
		const map = match[1] as string;
		found.set(map, [...(found.get(map) ?? []), { wave, carts, points, standing, hud, tanks, ok: ok === 1 }]);
	}
	return found;
}

const named = (part: Part): string => (part.carts > 0 ? "the cart" : part.points > 0 && part.standing === part.points ? "control points" : "neither");

/** Prints each map with a cart; whether every wave showed the part it was played on. */
export function reportParts(log: string): boolean {
	let fine = true;
	for (const [map, parts] of readParts(log)) {
		const wrong = parts.filter((part) => !part.ok).map((part) => `wave ${part.wave} on ${named(part)} had HUD type ${part.hud} and ${part.tanks} Tanks`);
		fine &&= wrong.length === 0;
		const played = parts.map((part) => `wave ${part.wave} on ${named(part)}`).join(", ");
		console.log(wrong.length > 0 ? `FAIL  ${map}, map parts: ${wrong.join("; ")}` : `pass  ${map}, map parts: ${played}`);
	}
	return fine;
}
