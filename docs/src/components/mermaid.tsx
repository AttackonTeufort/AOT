"use client";

import { useTheme } from "next-themes";
import { use, useEffect, useId, useState } from "react";

/*
 * A ```mermaid code block, drawn in the browser (source.config.ts turns the
 * block into <Mermaid chart="..." />). mermaid is loaded only on pages that
 * have a diagram, and redrawn for day or night.
 */
export function Mermaid({ chart }: { chart: string }) {
	const [mounted, setMounted] = useState(false);
	useEffect(() => {
		setMounted(true);
	}, []);
	return mounted ? <MermaidChart chart={chart} /> : null;
}

/* Hands the diagram's drawn width to the CSS (page-head.css caps it on a
 * phone). A tall top-down flow wider than its panel opens at its middle,
 * where it starts; a left-to-right one keeps its left edge. */
function fitDiagram(panel: HTMLDivElement | null) {
	if (!panel) return;
	const box = panel.querySelector("svg")?.viewBox.baseVal;
	if (!box?.width) return;
	panel.style.setProperty("--aot-diagram-width", `${box.width}px`);
	const overflow = panel.scrollWidth - panel.clientWidth;
	if (overflow > 0 && box.height > box.width) panel.scrollLeft = overflow / 2;
}

/* The landing's colours: postcard paper and ink on sand by day, the dark
 * panels by night (styles/tokens.css). Diagrams set their own accents with
 * classDef: BLU, RED and the bomb's orange read on both. */
const AOT_THEME = {
	day: {
		background: "#ead9b3",
		primaryColor: "#f6ecd2",
		primaryTextColor: "#2a2421",
		primaryBorderColor: "#6b5a45",
		secondaryColor: "#e0caa0",
		tertiaryColor: "#e0caa0",
		lineColor: "#6b5a45",
		textColor: "#2a2421",
		clusterBkg: "#e0caa0",
		clusterBorder: "#e0caa0",
		titleColor: "#2a2421",
		edgeLabelBackground: "#ead9b3",
		nodeTextColor: "#2a2421",
		stateBkg: "#f6ecd2",
		stateBorder: "#6b5a45",
		transitionColor: "#6b5a45",
		transitionLabelColor: "#2a2421",
		stateLabelColor: "#2a2421",
		compositeBackground: "#e0caa0",
		specialStateColor: "#2a2421",
		innerEndBackground: "#2a2421",
	},
	night: {
		darkMode: true,
		background: "#16212a",
		primaryColor: "#223947",
		primaryTextColor: "#f1e6cc",
		primaryBorderColor: "#b9b09b",
		secondaryColor: "#1d2b36",
		tertiaryColor: "#1d2b36",
		lineColor: "#b9b09b",
		textColor: "#f1e6cc",
		clusterBkg: "#1d2b36",
		clusterBorder: "#1d2b36",
		titleColor: "#f1e6cc",
		edgeLabelBackground: "#16212a",
		nodeTextColor: "#f1e6cc",
		stateBkg: "#223947",
		stateBorder: "#b9b09b",
		transitionColor: "#b9b09b",
		transitionLabelColor: "#f1e6cc",
		stateLabelColor: "#f1e6cc",
		compositeBackground: "#1d2b36",
		specialStateColor: "#f1e6cc",
		innerEndBackground: "#f1e6cc",
	},
};

const cache = new Map<string, Promise<unknown>>();

function once<T>(key: string, make: () => Promise<T>): Promise<T> {
	let promise = cache.get(key);
	if (!promise) {
		promise = make();
		cache.set(key, promise);
	}
	return promise as Promise<T>;
}

function MermaidChart({ chart }: { chart: string }) {
	const id = useId().replaceAll(":", "");
	const { resolvedTheme } = useTheme();
	const { default: mermaid } = use(once("mermaid", () => import("mermaid")));
	mermaid.initialize({
		// The page's own text face, read from the body so Mermaid measures
		// labels with the font it draws them in.
		fontFamily: getComputedStyle(document.body).fontFamily,
		// Verdana runs wide, so give each label line more room before
		// Mermaid wraps it on its own.
		flowchart: { wrappingWidth: 280 },
		securityLevel: "strict",
		startOnLoad: false,
		theme: "base",
		themeVariables: {
			...(resolvedTheme === "dark" ? AOT_THEME.night : AOT_THEME.day),
			fontSize: "15px",
		},
	});
	const { svg } = use(
		once(`${chart}:${resolvedTheme}`, () => mermaid.render(`mermaid-${id}`, chart.replaceAll("\\n", "\n"))),
	);
	return (
		<figure className="aot-mermaid-figure">
			{/* biome-ignore lint/security/noDangerouslySetInnerHtml: mermaid's own SVG, drawn with securityLevel strict */}
			<div className="aot-mermaid" dangerouslySetInnerHTML={{ __html: svg }} ref={fitDiagram} />
			{/* Shown on a phone only, where a wide diagram scrolls sideways. */}
			<figcaption className="aot-mermaid-hint">Swipe sideways to see the whole diagram.</figcaption>
		</figure>
	);
}
