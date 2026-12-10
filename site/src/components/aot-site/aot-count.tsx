import type { CSSProperties } from "react";

// A number that counts up from 0 as it scrolls into view (aot-site/scroll.css).
// The real number stays in the page, hidden only from sight while the count
// runs, so it holds the width (nothing moves) and is what screen readers and
// browsers without scroll-driven animation get.

export function AotCount({ value, label }: { label?: string; value: number }) {
	return (
		<span className="aot-count" style={{ "--c": value } as CSSProperties}>
			<span>{label ?? value}</span>
		</span>
	);
}
