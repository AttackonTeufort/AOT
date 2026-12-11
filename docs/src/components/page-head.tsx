import type { CSSProperties } from "react";
import { preload } from "react-dom";

import { GROUP_PHOTOS, HOME_PHOTO, type Stop } from "@/lib/stops";

/**
 * The band at the top of every page: a photo from the tour, the group as a
 * sticker, the title and the one-line description. The docs home swaps the
 * sticker for the logo, as the landing page's own title.
 */
export default function PageHead({ home, stop }: { home: boolean; stop: Stop }) {
	const photo = home ? HOME_PHOTO : GROUP_PHOTOS[stop.groupIndex % GROUP_PHOTOS.length];
	const src = `/docs/assets/maps/${photo}.webp`;
	// The photo is a CSS background, which the browser finds late; it is the
	// largest thing in the first screen, so ask for it with the HTML.
	preload(src, { as: "image", fetchPriority: "high" });
	const style = { "--img": `url("${src}")` } as CSSProperties;

	return (
		<header
			className="aot-head"
			data-group={stop.groupIndex % GROUP_PHOTOS.length}
			data-home={home ? "" : undefined}
			style={style}
		>
			{home ? (
				<>
					<p className="aot-head__pre">
						<a href="https://renown.tf" rel="noopener">
							renown.tf
						</a>{" "}
						presents
					</p>
					<div className="aot-head__brand">
						{/* biome-ignore lint/performance/noImgElement: static export, plain file */}
						<img
							alt="Attack on Teufort"
							height={178}
							src="/docs/assets/logo/aot-logo-white.svg"
							width={640}
						/>
						<span className="aot-head__sticker">The handbook</span>
					</div>
				</>
			) : (
				<p className="aot-head__tag">{stop.group}</p>
			)}
			<h1>{stop.title}</h1>
			{stop.description ? <p className="aot-head__dek">{stop.description}</p> : null}
		</header>
	);
}
