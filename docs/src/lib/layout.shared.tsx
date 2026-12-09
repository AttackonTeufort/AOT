import type { BaseLayoutProps } from "fumadocs-ui/layouts/shared";

import { DlcTag } from "@/components/dlc-tag";
import { LANDING_URL } from "./site";

/** The landing page's list of every map ("Next stops"). */
const MAP_LIST_URL = `${LANDING_URL.replace(/\/$/, "")}/#board-title`;

/** The header: the docs home, the landing page's AOT DLC tag, and the way
 * back to the landing's map list (the site root, a separate app, so plain
 * links and not Next ones). */
export function baseOptions(): BaseLayoutProps {
	return {
		links: [
			{
				// The landing's cream "AOT DLC" tag, with the pack's star count.
				children: <DlcTag />,
				type: "custom",
			},
			{
				// The way back to the landing's map list is one of its postcards.
				children: (
					<a className="aot-tour-card" href={MAP_LIST_URL}>
						{/* biome-ignore lint/performance/noImgElement: static export, plain file */}
						<img alt="" height={72} loading="lazy" src="/docs/assets/maps/2fort.webp" width={128} />
						<span>
							<small>Seen enough paperwork?</small>
							<b>Back to the maps</b>
						</span>
					</a>
				),
				type: "custom",
			},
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
