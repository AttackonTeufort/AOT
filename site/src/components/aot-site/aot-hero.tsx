import Image from "next/image";
import type { CSSProperties } from "react";
import { preload } from "react-dom";

import { fetchStars } from "@web/github";
import { fetchRelease } from "@web/release";

import { GithubButton } from "@/components/github-button";
import { InstallButton } from "@/components/install-button";
import { RENOWN_URL } from "@/lib/renown-data";
import { AotAgentDialog } from "./aot-agent";
import { AGENT_DIALOG } from "./aot-agent-facts";
import { cardPhoto, STOPS, TITLE_LETTERS } from "./aot-facts";

// The header of the Attack on Teufort page: a postcard title whose letters
// each hold a scene from one of the tour's maps, a "major update" sticker,
// a row of buttons and a fan of postcards, one per stop, that jump down to
// that stop. The buttons: Install (the latest release's zip, drawn only once
// a release exists: components/install-button.tsx), "Onboard your agent" (a
// dialog with prompts to paste into an AI agent: aot-agent.tsx) and GitHub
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

const HERO_PHOTO = "/assets/maps/ctf_2fort.webp";
const HERO_PHOTO_TALL = "/assets/maps/ctf_2fort-tall.webp";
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
	preload(HERO_PHOTO, { as: "image", fetchPriority: "high", media: WIDE_SCREEN });
	const [stars, release] = await Promise.all([
		fetchStars(fetch, "aot-site-build"),
		fetchRelease(fetch, "aot-site-build"),
	]);
	return (
		<div className="aot-hero">
			{/* The page's largest paint: tall screens get the part of the photo
			    they show (ctf_2fort-tall.webp, a 720x900 cut), at a third the bytes. */}
			<div aria-hidden className="aot-hero__sky">
				<picture>
					<source media={TALL_SCREEN} srcSet={HERO_PHOTO_TALL} />
					<img
						alt=""
						className="aot-hero__photo"
						decoding="async"
						fetchPriority="high"
						height={900}
						src={HERO_PHOTO}
						style={{ height: "100%", inset: 0, position: "absolute", width: "100%" }}
						width={1600}
					/>
				</picture>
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
					<a href={RENOWN_URL} rel="noopener">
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
						<svg aria-hidden className="aot-hero__icon" fill="currentColor" viewBox="0 0 24 24">
							<path
								clipRule="evenodd"
								d="M10.75 1.5h2.5V5H18a3 3 0 0 1 3 3v9.5a3 3 0 0 1-3 3H6a3 3 0 0 1-3-3V8a3 3 0 0 1 3-3h4.75V1.5ZM8.5 9.5a2 2 0 1 0 0 4 2 2 0 0 0 0-4Zm7 0a2 2 0 1 0 0 4 2 2 0 0 0 0-4ZM8 15.25V17h8v-1.75H8Z"
								fillRule="evenodd"
							/>
						</svg>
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
