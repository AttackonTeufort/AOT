import Image from "next/image";
import type { CSSProperties } from "react";

import {
	LOOKOUTS,
	type Lookout,
	STOPS,
	type TourStop,
} from "./aot-facts";
import { AotMission } from "./aot-mission";
import { AotRobot } from "./aot-robot";

/** Invoker command attributes, which React's types do not know yet. */
function invoke(target: string, command: "show-modal" | "close") {
	return { command, commandfor: target } as Record<string, string>;
}

// The tour: five numbered stops down a dashed route that draws itself as the
// page scrolls, a "watch out for" panel between some of them, and a torn
// note that introduces mercs on BLU. Each stop's photo opens big in a modal
// dialog through invoker commands (commandfor/command), with no script where
// the browser has them; aot-dialog-support.tsx fills in where it does not.

const KICKERS = [
	"Break a leg on",
	"Dust off your boots in",
	"Turn up the heat in",
	"Wrap up warm on",
	"Hold on tight in",
];

/** The line map in a scene's corner: the five stops as stations on one line,
 * this one lit. Each station jumps to its stop. */
function StopLine({ index }: { index: number }) {
	return (
		<nav aria-label={`Tour stops, stop ${index + 1} of ${STOPS.length}`} className="aot-stop__line">
			<p aria-hidden className="aot-stop__line-head">
				Stop {index + 1} of {STOPS.length}
			</p>
			<ol>
				{STOPS.map((item, at) => (
					<li data-at={at < index ? "past" : at === index ? "here" : "next"} key={item.id}>
						<a aria-current={at === index ? "location" : undefined} href={`#stop-${item.id}`}>
							<span aria-hidden className="aot-stop__line-dot">
								{at + 1}
							</span>
							<span className="aot-stop__line-name">{item.name}</span>
						</a>
					</li>
				))}
			</ol>
		</nav>
	);
}

function Stop({ stop, index }: { stop: TourStop; index: number }) {
	const side = index % 2 === 0 ? "left" : "right";
	const dialog = `aot-photo-${stop.id}`;
	return (
		<article
			aria-labelledby={`stop-${stop.id}-title`}
			className="aot-stop"
			data-side={side}
			id={`stop-${stop.id}`}
		>
			{/* The arrival: the map itself, edge to edge, with its station
			 * sign and the line map. The picture opens big. */}
			<div className="aot-stop__scene">
				<button
					aria-label={`See ${stop.name} bigger`}
					className="aot-stop__zoom"
					type="button"
					{...invoke(dialog, "show-modal")}
				>
					<Image
						alt={`${stop.name}, a ${stop.mode} map in Team Fortress 2`}
						className="aot-stop__photo"
						height={1080}
						loading="lazy"
						sizes="100vw"
						src={stop.photo}
						style={{ "--focus": stop.focus } as CSSProperties}
						width={1920}
					/>
					<svg aria-hidden="true" className="aot-stop__expand" viewBox="0 0 24 24">
						<path d="M4 10V4h6M20 14v6h-6M4 4l6 6M20 20l-6-6" />
					</svg>
				</button>
				<div className="aot-stop__plate">
					<p className="aot-stop__kicker">{KICKERS[index % KICKERS.length]}</p>
					<h3 className="aot-stop__title" id={`stop-${stop.id}-title`}>
						<span aria-hidden className="aot-stop__num">
							{index + 1}
						</span>
						<span className="aot-stop__name">{stop.name}</span>
					</h3>
				</div>
				<StopLine index={index} />
			</div>

			<div className="aot-stop__info">
				<div className="aot-stop__text">
					<p className="aot-stop__lead">
						<span className="aot-stop__mode" data-mode={stop.modeShort}>
							{stop.modeShort}
						</span>
						{stop.lead}
					</p>
					<p className="aot-stop__body">{stop.body}</p>
					<dl className="aot-stop__notes">
						{stop.notes.map(([term, value]) => (
							<div key={term}>
								<dt>{term}</dt>
								<dd>{value}</dd>
							</div>
						))}
					</dl>
				</div>
				<AotMission stopId={stop.id} />
			</div>

			<dialog
				aria-labelledby={`${dialog}-title`}
				className="aot-pop"
				closedby="any"
				id={dialog}
			>
				<p className="aot-pop__title" id={`${dialog}-title`}>
					{stop.name}
				</p>
				<button
					className="aot-pop__close"
					type="button"
					{...invoke(dialog, "close")}
				>
					Close
				</button>
				<Image
					alt={`${stop.name}, a ${stop.mode} map in Team Fortress 2, full size`}
					height={1080}
					loading="lazy"
					sizes="92vw"
					src={stop.photo}
					width={1920}
				/>
			</dialog>
		</article>
	);
}

function LookoutPanel({ lookout, index }: { lookout: Lookout; index: number }) {
	return (
		<div
			className="aot-look"
			data-shape={lookout.box[0] > lookout.box[1] ? "wide" : "tall"}
			style={
				{ "--tilt": index % 2 === 0 ? "-1.4deg" : "1.2deg" } as CSSProperties
			}
		>
			{/* The robot itself, live. It stands out of its panel. */}
			<div className="aot-look__art">
				<AotRobot
					id={lookout.id}
					label={lookout.name}
					model={lookout.model}
					still={lookout.art}
					box={lookout.box}
					stillSize={lookout.artSize}
				/>
			</div>
			<div className="aot-look__text">
				<p className="aot-kicker aot-kicker--light">{lookout.kicker}</p>
				<p className="aot-look__name">{lookout.name}</p>
				<p className="aot-look__body">{lookout.body}</p>
			</div>
		</div>
	);
}

function BluNote() {
	return (
		<div className="aot-note">
			<p className="aot-note__pre">Introducing</p>
			<p className="aot-note__tag">Mercs on BLU</p>
			<p className="aot-note__body">
				The robots could use a hand with the bomb. Join BLU, walk out with them
				and carry it in yourself.
			</p>
			<a className="aot-note__more" href="#blu">
				How it works
			</a>
		</div>
	);
}

export function AotTour() {
	return (
		<section aria-labelledby="tour-title" className="aot-tour" id="tour">
			<div className="aot-tour__intro">
				<p className="aot-kicker">Presenting</p>
				<h2 className="aot-h2" id="tour-title">
					A visitor's guide to Teufort
				</h2>
				<p className="aot-tour__sub">now under new management</p>
				<p className="aot-tour__lede">
					The robots got tired of queueing at Mann Co. depots. So they bought
					tickets to the maps you grew up on. Same waves, same upgrades, same
					bomb. A very different front yard.
				</p>
			</div>

			<div className="aot-tour__route-wrap">
				<div aria-hidden className="aot-tour__route" />
				{/* The bomb rides the tip of the route as it draws. */}
				<div aria-hidden className="aot-tour__bomb-track">
					<svg
						aria-hidden="true"
						className="aot-tour__bomb"
						viewBox="0 0 48 48"
					>
						<rect fill="#3b3b3b" height="9" rx="2" width="12" x="18" y="2" />
						<circle cx="24" cy="28" fill="#2a2a2a" r="18" />
						<circle
							cx="24"
							cy="28"
							fill="none"
							r="13"
							stroke="#454545"
							strokeWidth="3"
						/>
						<circle
							className="aot-tour__bomb-light"
							cx="24"
							cy="28"
							fill="#e8853d"
							r="5"
						/>
						<ellipse cx="16" cy="20" fill="#fff" opacity="0.18" rx="5" ry="3" />
					</svg>
				</div>
				{STOPS.map((stop, index) => {
					const look = LOOKOUTS.findIndex((item) => item.after === stop.id);
					return (
						<div
							className="aot-tour__leg"
							data-chapter={stop.id}
							key={stop.id}
						>
							<Stop index={index} stop={stop} />
							{look >= 0 ? (
								<LookoutPanel index={look} lookout={LOOKOUTS[look]} />
							) : null}
							{stop.id === "foundry" ? <BluNote /> : null}
						</div>
					);
				})}
			</div>
		</section>
	);
}
