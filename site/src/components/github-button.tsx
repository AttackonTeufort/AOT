"use client";

import { AOT_URL, followStars, GITHUB_MARK_BOX, GITHUB_MARK_PATH, starsLabel, starsText } from "@web/github";
import { useEffect, useState } from "react";

// The hero's GitHub button, in the row of buttons under the title: the mark,
// a star and the repository's real star count (../../../web/github.ts). It
// shows the count the page was built with and swaps in GitHub's current one
// once the page is open.

export function GithubButton({ stars: built }: { stars: number | null }) {
	const [stars, setStars] = useState(built);
	useEffect(() => followStars(setStars), []);
	return (
		<a
			aria-label={starsLabel(stars)}
			className="aot-btn aot-stars"
			href={AOT_URL}
			rel="noopener"
			target="_blank"
			title="Attack on Teufort on GitHub"
		>
			<svg aria-hidden className="aot-hero__icon" fill="currentColor" viewBox={GITHUB_MARK_BOX}>
				<path clipRule="evenodd" d={GITHUB_MARK_PATH} fillRule="evenodd" />
			</svg>
			<span className="aot-stars__word">GitHub</span>
			<span className="aot-hero__chip">
				<span aria-hidden>★</span>
				{starsText(stars)}
			</span>
		</a>
	);
}
