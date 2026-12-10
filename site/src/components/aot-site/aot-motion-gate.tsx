"use client";

import { useEffect } from "react";

// The page's looping pictures (the rolling map wall, the road map drawing,
// the giant at the door, the minute clock, the bomb's throb, the blueprint
// pin) keep running off screen and cost a phone a frame every frame. This
// marks each part of the page data-away while none of it is in view, and
// more-motion.css pauses the loops inside a part that is away.

const PARTS = ".aot > main > *";

export function AotMotionGate() {
	useEffect(() => {
		if (typeof IntersectionObserver === "undefined") {
			return;
		}
		const observer = new IntersectionObserver((entries) => {
			for (const entry of entries) {
				entry.target.toggleAttribute("data-away", !entry.isIntersecting);
			}
		});
		for (const part of document.querySelectorAll(PARTS)) {
			observer.observe(part);
		}
		return () => observer.disconnect();
	}, []);

	return null;
}
