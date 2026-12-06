import Image from "next/image";
import type { CSSProperties } from "react";

import { DLC_URL, formatStars, getDlcStars } from "@/lib/github-stars";
import { RENOWN_URL } from "@/lib/renown-data";
import { STOPS, TITLE_LETTERS } from "./aot-facts";

// The header of the Attack on Teufort page: a postcard title whose letters
// each hold a scene from one of the tour's maps, a "major update" sticker,
// a fan of postcards, one per stop, that jump down to that stop, and in the
// corner the content pack's GitHub link with its star count (read at build).

export async function AotHero() {
	const stars = await getDlcStars();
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

			<div className="aot-hero__inner">
				<a
					aria-label={
						stars === null
							? "AOT content pack on GitHub"
							: `AOT content pack on GitHub, ${stars} ${stars === 1 ? "star" : "stars"}`
					}
					className="aot-stars"
					href={DLC_URL}
					rel="noopener"
					target="_blank"
					title="The AOT content pack on GitHub"
				>
					<svg
						aria-hidden
						className="aot-stars__mark"
						fill="currentColor"
						viewBox="0 0 16 16"
					>
						<path d="M8 0C3.58 0 0 3.58 0 8c0 3.54 2.29 6.53 5.47 7.59.4.07.55-.17.55-.38 0-.19-.01-.82-.01-1.49-2.01.37-2.53-.49-2.69-.94-.09-.23-.48-.94-.82-1.13-.28-.15-.68-.52-.01-.53.63-.01 1.08.58 1.23.82.72 1.21 1.87.87 2.33.66.07-.52.28-.87.51-1.07-1.78-.2-3.64-.89-3.64-3.95 0-.87.31-1.59.82-2.15-.08-.2-.36-1.02.08-2.12 0 0 .67-.21 2.2.82.64-.18 1.32-.27 2-.27.68 0 1.36.09 2 .27 1.53-1.04 2.2-.82 2.2-.82.44 1.1.16 1.92.08 2.12.51.56.82 1.27.82 2.15 0 3.07-1.87 3.75-3.65 3.95.29.25.54.73.54 1.48 0 1.07-.01 1.93-.01 2.2 0 .21.15.46.55.38A8.013 8.013 0 0016 8c0-4.42-3.58-8-8-8z" />
					</svg>
					AOT DLC
					{stars === null ? null : (
						<span className="aot-stars__count">
							<span aria-hidden>★</span>
							{formatStars(stars)}
						</span>
					)}
				</a>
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
