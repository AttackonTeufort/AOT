"use client";

import { useEffect } from "react";

// Stops pictures being dragged off the Attack on Teufort page. CSS covers
// Chrome and Safari (base-and-hero.css); Firefox ignores user-drag and needs
// this. A link or button wrapping a picture counts too.

export function AotNoDrag() {
	useEffect(() => {
		const onDragStart = (event: DragEvent) => {
			const target = event.target as Element | null;
			if (
				target?.closest?.(".aot") &&
				(target.matches?.("img, svg, canvas, video") ||
					target.querySelector?.("img, svg, canvas, video"))
			) {
				event.preventDefault();
			}
		};
		document.addEventListener("dragstart", onDragStart);
		return () => document.removeEventListener("dragstart", onDragStart);
	}, []);

	return null;
}
