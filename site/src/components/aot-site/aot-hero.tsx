import Image from "next/image";
import type { CSSProperties } from "react";

import { fetchStars } from "@web/github";

import { GithubButton } from "@/components/github-button";
import { RENOWN_URL } from "@/lib/renown-data";
import { STOPS, TITLE_LETTERS } from "./aot-facts";

// The header of the Attack on Teufort page: a postcard title whose letters
// each hold a scene from one of the tour's maps, a "major update" sticker,
// a fan of postcards, one per stop, that jump down to that stop, and in the
// corner the GitHub button with the repository's star count (read at build,
// then live on the open page: components/github-button.tsx).

/** The flank robots: a Giant Heavy and a Soldier on the left, a Sentry Buster
 * and a Demoman on the right, the giants in front. Sizes of the cut-outs. */
const HERO_ROBOTS = [
	{ art: "soldier", height: 640, spot: "left-back", width: 362 },
	{ art: "heavy_giant", height: 640, spot: "left", width: 497 },
	{ art: "demo", height: 640, spot: "right-back", width: 347 },
	{ art: "sentry_buster", height: 640, spot: "right", width: 360 },
] as const;

export async function AotHero() {
	const stars = await fetchStars(fetch, "aot-site-build");
	return (
		<div className="aot-hero">
			<div aria-hidden className="aot-hero__sky">
				<Image
					alt=""
					className="aot-hero__photo"
					fetchPriority="high"
					fill
					loading="eager"
					preload
					sizes="100vw"
					src="/assets/maps/ctf_2fort.webp"
				/>
			</div>

			{/* Robots on the flanks of the postcards, a layer between the photo
			    and the words that moves at its own speed on scroll. */}
			<div aria-hidden className="aot-hero__robots">
				{HERO_ROBOTS.map((robot) => (
					<img
						alt=""
						className="aot-hero__robot"
						data-spot={robot.spot}
						decoding="async"
						fetchPriority="low"
						height={robot.height}
						key={robot.spot}
						src={`/assets/robots/march/${robot.art}.webp`}
						width={robot.width}
					/>
				))}
			</div>

			<div className="aot-hero__inner">
				<GithubButton stars={stars} />
				<p className="aot-hero__pre">
					<a href={RENOWN_URL} rel="noopener">
						renown.tf
					</a>{" "}
					presents
				</p>
				<h1 className="aot-title">
					<span className="aot-title__small">Attack on</span>
					{/* Each letter is two layers: a cream outline with a hard
					    shadow behind, and the scene clipped to the glyph in front. */}
					<span className="aot-title__big">
						{TITLE_LETTERS.map((item, index) => (
							<span
								className="aot-title__letter"
								// biome-ignore lint/suspicious/noArrayIndexKey: fixed letters
								key={index}
								style={
									{
										"--at": item.at,
										"--i": index,
										"--img": `url("${item.photo}")`,
									} as CSSProperties
								}
							>
								<span aria-hidden className="aot-title__shade">
									{item.letter}
								</span>
								<span className="aot-title__fill">{item.letter}</span>
							</span>
						))}
					</span>
				</h1>
				<p className="aot-sticker">Major update</p>
				<p className="aot-hero__dek">
					Mann vs. Machine comes to the maps you know. Five stops, one bomb and
					a whole lot of robots.
				</p>

				<nav aria-label="Tour stops" className="aot-cards">
					<ol>
						{STOPS.map((stop, index) => (
							<li key={stop.id} style={{ "--i": index - 2 } as CSSProperties}>
								<a className="aot-card" href={`#stop-${stop.id}`}>
									<Image
										alt=""
										className="aot-card__photo"
										height={360}
										loading="eager"
										sizes="(max-width: 700px) 240px, 600px"
										src={stop.photo}
										style={{ "--focus": stop.focus } as CSSProperties}
										width={220}
									/>
									<span className="aot-card__num">{index + 1}</span>
									<span className="aot-card__name">{stop.name}</span>
									<span className="aot-card__mode">{stop.modeShort}</span>
								</a>
							</li>
						))}
					</ol>
				</nav>
			</div>
		</div>
	);
}
