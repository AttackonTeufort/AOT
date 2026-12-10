import type { CSSProperties } from "react";

import { cardPhoto, STOPS } from "./aot-facts";
import { stopMission } from "./aot-facts-more";
import { LOCALS } from "./aot-locals-facts";

// Between the header and the tour: the whole tour's robots at once. The
// section holds still while it scrolls (aot-site/scroll.css): the robots march
// in class by class, the count climbs stop by stop through each mission's
// robots, and the map behind changes with the stop being counted. Without
// scroll-driven animation, or with reduced motion, it is a still picture of
// the same thing. The robot cut-outs are the live stage's models at rest
// (public/assets/robots/march).

const NUMBER = new Intl.NumberFormat("en-US");
const MARCH = "/assets/robots/march";

/** The line-up, back to front of the column: the front rank's classes in the
 * order of "Meet the locals", then the giants, the Sentry Buster and a Tank. */
const FRONT = ["scout", "soldier", "pyro", "demo", "heavy", "engineer", "medic", "sniper", "spy"];
const BACK: [id: string, art: string][] = [
	["soldier_giant", "soldier"],
	["heavy_giant", "heavy_giant"],
	["pyro_giant", "pyro"],
	["sentry_buster", "sentry_buster"],
	["tank", "tank"],
];

/** The cut-outs' width over height, so each one holds its box before it loads. */
const SHAPE: Record<string, number> = {
	demo: 347 / 640,
	engineer: 331 / 640,
	heavy: 435 / 640,
	heavy_giant: 497 / 640,
	medic: 237 / 640,
	pyro: 486 / 640,
	scout: 385 / 640,
	sentry_buster: 360 / 640,
	sniper: 337 / 640,
	soldier: 362 / 640,
	spy: 264 / 640,
	tank: 657 / 520,
};

/** How tall each one stands, from the line-up's stage sizes; a Tank stands
 * about as tall as a giant. */
function tallOf(id: string): number {
	if (id === "tank") {
		return 104;
	}
	return LOCALS.find((local) => local.id === id)?.tall ?? 70;
}

function nameOf(id: string): string {
	return LOCALS.find((local) => local.id === id)?.name ?? id;
}

function Robot({ art, id, order }: { art: string; id: string; order: number }) {
	return (
		<img
			alt=""
			className="aot-wave__robot"
			decoding="async"
			height={640}
			loading="lazy"
			src={`${MARCH}/${art}.webp`}
			style={
				{
					"--m": order,
					"--shape": SHAPE[art],
					"--tall": tallOf(id),
				} as CSSProperties
			}
			title={nameOf(id)}
			width={Math.round(640 * SHAPE[art])}
		/>
	);
}

export function AotWave() {
	const stops = STOPS.map((stop) => ({
		...stop,
		robots: stopMission(stop.id)?.robots ?? 0,
	})).filter((stop) => stop.robots > 0);
	if (stops.length === 0) {
		return null;
	}
	const total = stops.reduce((sum, stop) => sum + stop.robots, 0);
	// The count reaches each stop's running total as that stop finishes.
	let running = 0;
	const marks: Record<string, number> = {};
	stops.forEach((stop, index) => {
		running += stop.robots;
		marks[`--c${index + 1}`] = running;
	});
	const first = stops[0];
	const last = stops[stops.length - 1];

	return (
		<section
			aria-labelledby="wave-title"
			className="aot-wave"
			style={{ "--stops": stops.length } as CSSProperties}
		>
			<div className="aot-wave__stage">
				<div aria-hidden className="aot-wave__maps">
					{stops.map((stop, index) => (
						<img
							alt=""
							decoding="async"
							height={360}
							key={stop.id}
							loading="lazy"
							src={cardPhoto(stop.photo)}
							style={{ "--j": index, "--focus": stop.focus } as CSSProperties}
							width={640}
						/>
					))}
				</div>

				<div className="aot-wave__head">
					<p className="aot-kicker">The whole tour</p>
					<h2 className="aot-wave__title" id="wave-title">
						<span className="aot-wave__num" style={marks as CSSProperties}>
							<span>{NUMBER.format(total)}</span>
							<span aria-hidden className="aot-wave__count">
								<span />
							</span>
						</span>
						<span className="aot-wave__unit">
							robots from {first.name} to {last.name}
						</span>
					</h2>
				</div>

				<div aria-hidden className="aot-wave__ranks">
					<div className="aot-wave__rank" data-rank="back">
						{BACK.map(([id, art], index) => (
							<Robot art={art} id={id} key={id} order={FRONT.length + index} />
						))}
					</div>
					<div className="aot-wave__rank" data-rank="front">
						{FRONT.map((id, index) => (
							<Robot art={id} id={id} key={id} order={index} />
						))}
					</div>
				</div>

				<ol aria-label="Robots at each stop" className="aot-wave__stops">
					{stops.map((stop, index) => (
						<li key={stop.id} style={{ "--j": index } as CSSProperties}>
							<a href={`#stop-${stop.id}`}>
								<span className="aot-wave__stop-num">{index + 1}</span>
								<span className="aot-wave__stop-name">{stop.name}</span>
								<span className="aot-wave__stop-count">
									{NUMBER.format(stop.robots)} robots
								</span>
							</a>
						</li>
					))}
				</ol>
			</div>
		</section>
	);
}
