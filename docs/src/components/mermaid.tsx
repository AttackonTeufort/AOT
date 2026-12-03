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
		fontFamily: "inherit",
		securityLevel: "strict",
		startOnLoad: false,
		theme: resolvedTheme === "dark" ? "dark" : "default",
	});
	const { svg } = use(
		once(`${chart}:${resolvedTheme}`, () => mermaid.render(`mermaid-${id}`, chart.replaceAll("\\n", "\n"))),
	);
	// biome-ignore lint/security/noDangerouslySetInnerHtml: mermaid's own SVG, drawn with securityLevel strict
	return <div className="aot-mermaid" dangerouslySetInnerHTML={{ __html: svg }} />;
}
