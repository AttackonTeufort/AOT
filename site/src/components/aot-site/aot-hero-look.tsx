"use client";

import { useEffect } from "react";

// AOT #18: the flank robots of the header turn to look at the cursor. This
// only writes where to look, as --look-x and --look-y on .aot-hero (-1 to 1
// across the header) and data-look for why; hero-look.css turns each robot
// with a CSS transition, so there is no frame loop here at all.
//
//  - Mouse or pen: the robots follow it, at most one write per frame, and
//    only while the cursor moves. When it leaves the page they glance.
//  - Touch screens (no cursor): the robots glance round every few seconds,
//    and look at a finger where it taps, for a moment after it lifts.
//  - Header out of view (aot-motion-gate.tsx sets data-away): no writes, no
//    glances. Reduced motion: nothing runs. Screens up to 1100px wide hide
//    the robots (wave.css), so nothing runs there either.

/** Where wave.css shows the flank robots. */
const ROBOTS_SHOWN = "(min-width: 1101px)";
const STILL = "(prefers-reduced-motion: reduce)";
/** How long the robots keep looking at a tap after the finger lifts. */
const TAP_HOLD = 2400;
/** A glance every GLANCE_MIN to GLANCE_MIN + GLANCE_SPREAD ms. */
const GLANCE_MIN = 3200;
const GLANCE_SPREAD = 2800;
/** Wait this long after a cursor leaves before the first glance. */
const LET_GO = 1500;

const clamp = (value: number) => Math.max(-1, Math.min(1, value));

export function AotHeroLook() {
	useEffect(() => {
		const hero = document.querySelector<HTMLElement>(".aot-hero");
		if (!hero) {
			return;
		}
		const shown = window.matchMedia(ROBOTS_SHOWN);
		const still = window.matchMedia(STILL);
		const live = () => shown.matches && !still.matches && !hero.hasAttribute("data-away");

		let frame = 0;
		let glanceTimer = 0;
		let x = 0;
		let y = 0;

		const look = (nextX: number, nextY: number, why: string) => {
			hero.style.setProperty("--look-x", nextX.toFixed(3));
			hero.style.setProperty("--look-y", nextY.toFixed(3));
			hero.dataset.look = why;
		};

		// A random spot in the middle of the header: the robots heard something.
		const glance = () => {
			window.clearTimeout(glanceTimer);
			glanceTimer = window.setTimeout(glance, GLANCE_MIN + Math.random() * GLANCE_SPREAD);
			if (live()) {
				look(Math.random() * 1.4 - 0.7, Math.random() * 0.6 - 0.4, "glance");
			}
		};
		const glanceSoon = (delay: number) => {
			window.clearTimeout(glanceTimer);
			glanceTimer = window.setTimeout(glance, delay);
		};

		const write = () => {
			frame = 0;
			const box = hero.getBoundingClientRect();
			look(
				clamp(((x - box.left) / box.width) * 2 - 1),
				clamp(((y - box.top) / box.height) * 2 - 1),
				hero.dataset.look === "tap" ? "tap" : "cursor",
			);
		};

		const follow = (event: PointerEvent) => {
			if (!live()) {
				return;
			}
			x = event.clientX;
			y = event.clientY;
			if (event.pointerType === "touch") {
				hero.dataset.look = "tap";
				glanceSoon(TAP_HOLD);
			} else {
				if (hero.dataset.look === "glance") {
					delete hero.dataset.look;
				}
				window.clearTimeout(glanceTimer);
			}
			if (!frame) {
				frame = window.requestAnimationFrame(write);
			}
		};
		const lift = (event: PointerEvent) => {
			if (event.pointerType === "touch") {
				glanceSoon(TAP_HOLD);
			}
		};
		const leave = () => glanceSoon(LET_GO);
		const settle = () => {
			if (still.matches || !shown.matches) {
				window.clearTimeout(glanceTimer);
				delete hero.dataset.look;
			} else {
				glanceSoon(LET_GO);
			}
		};

		// Touch screens and mice that have not moved yet start by glancing.
		glanceSoon(LET_GO);

		window.addEventListener("pointermove", follow, { passive: true });
		window.addEventListener("pointerdown", follow, { passive: true });
		window.addEventListener("pointerup", lift, { passive: true });
		window.addEventListener("pointercancel", lift, { passive: true });
		document.documentElement.addEventListener("pointerleave", leave);
		window.addEventListener("blur", leave);
		shown.addEventListener("change", settle);
		still.addEventListener("change", settle);
		return () => {
			window.cancelAnimationFrame(frame);
			window.clearTimeout(glanceTimer);
			window.removeEventListener("pointermove", follow);
			window.removeEventListener("pointerdown", follow);
			window.removeEventListener("pointerup", lift);
			window.removeEventListener("pointercancel", lift);
			document.documentElement.removeEventListener("pointerleave", leave);
			window.removeEventListener("blur", leave);
			shown.removeEventListener("change", settle);
			still.removeEventListener("change", settle);
		};
	}, []);

	return null;
}
