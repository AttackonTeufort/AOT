import type { BaseLayoutProps } from "fumadocs-ui/layouts/shared";

import { LANDING_URL, REPO_URL } from "./site";

/** The header: the docs home, the landing page (the site root, a
 * separate app, so a plain link and not a Next one) and the repo. */
export function baseOptions(): BaseLayoutProps {
	return {
		links: [
			{
				// The way back to the landing page is one of its own postcards.
				children: (
					<a className="aot-tour-card" href={LANDING_URL}>
						{/* biome-ignore lint/performance/noImgElement: static export, plain file */}
						<img alt="" height={72} loading="lazy" src="/docs/assets/maps/2fort.webp" width={128} />
						<span>
							<small>Seen enough paperwork?</small>
							<b>Back to the tour</b>
						</span>
					</a>
				),
				type: "custom",
			},
			{ external: true, text: "Source on GitHub", url: REPO_URL },
		],
		nav: {
			title: (
				<span className="aot-nav-title">
					{/* The tower, one colour: black by day, white by night (global.css). */}
					<span aria-hidden className="aot-nav-mark" />
					<span>
						<b>Attack on Teufort</b>
						<small>Docs</small>
					</span>
				</span>
			),
			url: "/",
		},
	};
}
