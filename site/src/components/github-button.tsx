"use client";

import { AOT_URL, followStars, GITHUB_MARK_PATH, starsLabel, starsText } from "@web/github";
import { useEffect, useState } from "react";

// The hero's GitHub button: the mark, a star and the repository's real star
// count (../../../web/github.ts). It shows the count the page was built with
// and swaps in GitHub's current one once the page is open.

export function GithubButton({ stars: built }: { stars: number | null }) {
	const [stars, setStars] = useState(built);
	useEffect(() => followStars(setStars), []);
	return (
		<a
			aria-label={starsLabel(stars)}
			className="aot-stars"
			href={AOT_URL}
			rel="noopener"
			target="_blank"
			title="Attack on Teufort on GitHub"
		>
			<svg aria-hidden className="aot-stars__mark" fill="currentColor" viewBox="0 0 16 16">
				<path d={GITHUB_MARK_PATH} />
			</svg>
			GitHub
			<span className="aot-stars__count">
				<span aria-hidden>★</span>
				{starsText(stars)}
			</span>
		</a>
	);
}
