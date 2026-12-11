import type { BaseLayoutProps } from "fumadocs-ui/layouts/shared";

import { GithubButton } from "@/components/github-button";
import { LANDING_URL } from "./site";

/** The landing page's list of every map ("Next stops"). */
const MAP_LIST_URL = `${LANDING_URL.replace(/\/$/, "")}/#board-title`;

/** The sidebar's links, under the floating header (components/site-header.tsx):
 * the landing's GitHub button with the repository's star count (read at
 * build: app/layout.tsx), shown in the phone's drawer only because the
 * header has it on wider screens, and the way back to the landing's map list
 * (the site root, a separate app, so plain links and not Next ones). */
export function baseOptions(stars: number | null): BaseLayoutProps {
	return {
		links: [
			{
				// The landing's cream GitHub button: mark, star and count.
				children: <GithubButton stars={stars} />,
				type: "custom",
			},
			{
				// The way back to the landing's map list is one of its postcards.
				children: (
					<a className="aot-tour-card" href={MAP_LIST_URL}>
						{/* biome-ignore lint/performance/noImgElement: static export, plain file */}
						<img alt="" height={72} loading="lazy" src="/docs/assets/maps/2fort-thumb.webp" width={128} />
						<span>
							<small>Seen enough paperwork?</small>
							<b>Back to the maps</b>
						</span>
					</a>
				),
				type: "custom",
			},
		],
		nav: { url: "/" },
	};
}
