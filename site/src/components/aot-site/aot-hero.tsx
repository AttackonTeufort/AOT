import Image from "next/image";
import type { CSSProperties } from "react";
import { preload } from "react-dom";

import { fetchStars } from "@web/github";
import { fetchRelease } from "@web/release";

import { GithubButton } from "@/components/github-button";
import { InstallButton } from "@/components/install-button";
import { RENOWN_URL } from "@/lib/renown-data";
import { AotAgentDialog } from "./aot-agent";
import { AGENT_DIALOG, AGENT_LOGOS } from "./aot-agent-facts";
import { cardPhoto, STOPS, TITLE_LETTERS } from "./aot-facts";

// The header of the Attack on Teufort page: a postcard title whose letters
// each hold a scene from one of the tour's maps, a "major update" sticker,
// a row of buttons and a fan of postcards, one per stop, that jump down to
// that stop. The buttons: Install (the latest release's zip, drawn only once
// a release exists: components/install-button.tsx), "Onboard your agent" (the
// agents' marks, and a dialog with prompts to paste into one: aot-agent.tsx) and GitHub
// with the repository's star count (components/github-button.tsx). The
// release and the count are read at build, then live on the open page.

/** Opens the "Onboard your agent" dialog: an invoker command, as plain attributes. */
const OPEN_AGENT = { command: "show-modal", commandfor: AGENT_DIALOG } as Record<string, string>;

/** The flank robots: a Giant Heavy and a Soldier on the left, a Sentry Buster
 * and a Demoman on the right, the giants in front. Sizes of the cut-outs. */
const HERO_ROBOTS = [
	{ art: "soldier", height: 640, spot: "left-back", width: 362 },
	{ art: "heavy_giant", height: 640, spot: "left", width: 497 },
	{ art: "demo", height: 640, spot: "right-back", width: 347 },
	{ art: "sentry_buster", height: 640, spot: "right", width: 360 },
] as const;

/** DeGroot Keep at dusk, under siege (AOT #18; a Team Fortress Wiki picture, cut and graded). */
const HERO_PHOTO = "/assets/maps/hero-castle.webp";
const HERO_PHOTO_SET =
	"/assets/maps/hero-castle.webp 1600w, /assets/maps/hero-castle@1.5x.webp 2400w";
const HERO_PHOTO_TALL = "/assets/maps/hero-castle-tall.webp";
/** Embers rising from the tower fires (siege.css places each one). */
const EMBERS = 8;
const TALL_SCREEN = "(max-width: 900px) and (max-aspect-ratio: 3/4)";
const WIDE_SCREEN = "not all and (max-width: 900px) and (max-aspect-ratio: 3/4)";
/** Where wave.css hides the flank robots. */
const ROBOTS_HIDDEN = "(max-width: 1100px)";
/** A 1x1 see-through GIF, for a picture source that should fetch nothing. */
const EMPTY_PIXEL =
	"data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7";

export async function AotHero() {
	// One preload per screen shape, so a phone never fetches the wide photo.
	preload(HERO_PHOTO_TALL, { as: "image", fetchPriority: "high", media: TALL_SCREEN });
	preload(HERO_PHOTO, {
		as: "image",
		fetchPriority: "high",
		imageSizes: "100vw",
		imageSrcSet: HERO_PHOTO_SET,
		media: WIDE_SCREEN,
	});
	const [stars, release] = await Promise.all([
		fetchStars(fetch, "aot-site-build"),
		fetchRelease(fetch, "aot-site-build"),
	]);
	return (
		<div className="aot-hero">
			{/* The page's largest paint: tall screens get the part of the photo
			    they show (hero-castle-tall.webp, a 720x900 cut), at half the bytes.
			    Over it, the siege (siege.css): a dusk sky, tower fires that
			    flicker and embers, CSS only, held still while the hero is out
			    of view (aot-motion-gate.tsx) or motion is reduced. */}
			<div aria-hidden className="aot-hero__sky">
				<picture>
					<source media={TALL_SCREEN} srcSet={HERO_PHOTO_TALL} />
					<img
						alt=""
						className="aot-hero__photo"
						decoding="async"
						fetchPriority="high"
						height={900}
						sizes="100vw"
						src={HERO_PHOTO}
						srcSet={HERO_PHOTO_SET}
						style={{ height: "100%", inset: 0, position: "absolute", width: "100%" }}
						width={1600}
					/>
				</picture>
				<div className="aot-siege aot-siege--dusk" />
				{/* The fires sit on the castle's towers, so they move with the
				    photo on scroll (scroll.css). */}
				<div className="aot-siege aot-siege--fires">
					<div className="aot-siege aot-siege--embers">
						{Array.from({ length: EMBERS }, (_, index) => (
							// biome-ignore lint/suspicious/noArrayIndexKey: fixed dots
							<i key={index} />
						))}
					</div>
					<div className="aot-siege aot-siege--glow" />
				</div>
			</div>

			{/* Robots on the flanks of the postcards, a layer between the photo
			    and the words that moves at its own speed on scroll. Screens up
			    to 1100px wide hide them (wave.css), so there the picture's
			    source is an empty pixel and the files never download. The
			    Giant Heavy is the largest paint on wide screens: high priority. */}
			<div aria-hidden className="aot-hero__robots">
				{HERO_ROBOTS.map((robot) => (
					<picture key={robot.spot}>
						<source media={ROBOTS_HIDDEN} srcSet={EMPTY_PIXEL} />
						<img
							alt=""
							className="aot-hero__robot"
							data-spot={robot.spot}
							decoding="async"
							fetchPriority={robot.spot === "left" ? "high" : "low"}
							height={robot.height}
							src={`/assets/robots/march/${robot.art}.webp`}
							width={robot.width}
						/>
					</picture>
				))}
			</div>

			<div className="aot-hero__inner">
				<p className="aot-hero__pre">
					<a href={RENOWN_URL}>
						renown.tf
					</a>{" "}
					presents
				</p>
				<h1 className="aot-title">
					<span className="aot-title__small">Attack on</span>{" "}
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
										"--img": `url("${cardPhoto(item.photo)}")`,
									} as CSSProperties
								}
							>
								{/* The outline draws its letter from CSS (::before), so
								    search engines and copy read the title once. */}
								<span
									aria-hidden
									className="aot-title__shade"
									data-letter={item.letter}
								/>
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

				<div className="aot-hero__actions">
					<InstallButton release={release} />
					<button className="aot-btn aot-onboard" type="button" {...OPEN_AGENT}>
						<span aria-hidden className="aot-agents">
							{AGENT_LOGOS.map((logo) => (
								<span className="aot-agents__chip" key={logo.file}>
									<img alt="" decoding="async" fetchPriority="low" height={16} src={`/assets/logos/${logo.file}.svg`} width={16} />
								</span>
							))}
						</span>
						Onboard your agent
					</button>
					<GithubButton stars={stars} />
				</div>

				<nav aria-label="Tour stops" className="aot-cards">
					<ol>
						{STOPS.map((stop, index) => (
							<li key={stop.id} style={{ "--i": index - 2 } as CSSProperties}>
								<a className="aot-card" href={`#stop-${stop.id}`}>
									<Image
										alt=""
										className="aot-card__photo"
										fetchPriority="low"
										height={240}
										loading="eager"
										sizes="(max-width: 700px) 240px, 600px"
										src={cardPhoto(stop.photo)}
										style={{ "--focus": stop.focus } as CSSProperties}
										width={300}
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
			<AotAgentDialog />
		</div>
	);
}
