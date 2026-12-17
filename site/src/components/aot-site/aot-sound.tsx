"use client";

import { useEffect, useSyncExternalStore } from "react";

import {
	initSound,
	setSound,
	soundIsOn,
	subscribeSound,
} from "@/lib/aot-sound";

// The page's sound switch, in the bottom right corner the whole way down: a
// cream tag like the GitHub one. Off, a speaker with a cross. On, it turns
// orange and three bars keep the music's beat (still, for reduced motion).
// What plays: lib/aot-sound.ts. Styles: aot-site/sound.css.

export function AotSound() {
	const on = useSyncExternalStore(subscribeSound, soundIsOn, () => false);
	useEffect(() => initSound(), []);
	return (
		<button
			aria-pressed={on}
			className="aot-sound"
			onClick={() => setSound(!on)}
			title={on ? "Turn the sound off" : "Turn on the music and the robots' voices"}
			type="button"
		>
			<svg
				aria-hidden
				className="aot-sound__icon"
				fill="none"
				stroke="currentColor"
				strokeLinecap="round"
				strokeLinejoin="round"
				strokeWidth={2}
				viewBox="0 0 24 24"
			>
				<path d="M4 9.5h3.5L12 5.5v13l-4.5-4H4z" fill="currentColor" />
				{on ? null : <path d="m16 9.5 5 5m0-5-5 5" />}
			</svg>
			{on ? (
				<span aria-hidden className="aot-sound__bars">
					<i />
					<i />
					<i />
				</span>
			) : null}
			Sound
		</button>
	);
}
