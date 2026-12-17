"use client";

import { useEffect } from "react";

// The page's looping pictures (the rolling map wall, the road map drawing,
// the giant at the door, the minute clock, the bomb's throb, the blueprint
// pin and its marching robots) keep running off screen and cost a phone a
// frame every frame. This marks each part of the page data-away while none
// of it is in view, and more-motion.css pauses the CSS loops inside a part
// that is away. SVG animations (the blueprint's <animateMotion> robots) take
// no CSS, so their drawings are paused here: one running anywhere on the page
// has the browser draw 60 frames a second, even at the top of the page.

/** The parts of the page, and the header's hero (its tower fires and embers). */
const PARTS = ".aot > main > *, .aot-hero";

/** Pauses or resumes the SVG animations inside a part of the page. */
function holdDrawings(part: Element, away: boolean) {
	for (const svg of part.querySelectorAll("svg")) {
		if (away) {
			svg.pauseAnimations();
		} else {
			svg.unpauseAnimations();
		}
	}
}

export function AotMotionGate() {
	useEffect(() => {
		if (typeof IntersectionObserver === "undefined") {
			return;
		}
		const observer = new IntersectionObserver((entries) => {
			for (const entry of entries) {
				entry.target.toggleAttribute("data-away", !entry.isIntersecting);
				holdDrawings(entry.target, !entry.isIntersecting);
			}
		});
		for (const part of document.querySelectorAll(PARTS)) {
			observer.observe(part);
		}
		return () => observer.disconnect();
	}, []);

	return null;
}
