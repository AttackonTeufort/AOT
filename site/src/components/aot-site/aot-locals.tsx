"use client";

import Image from "next/image";
import { type CSSProperties, useState } from "react";

import { RobotStage } from "@/components/robot-stage/robot-stage";
import { robotSays } from "@/lib/aot-sound";
import { robotMaps } from "@/lib/aot-data";
import { STOPS } from "./aot-facts";
import { STOP_MAPS } from "./aot-facts-more";
import { FIRST_LOCAL, LOCALS, type Local } from "./aot-locals-facts";

// "Meet the locals": the line-up. TF2's wave bar is the picker: choose a
// robot and the game's own model steps out of the bomb bay, live, watching
// the cursor. Its card says what it does and lights the tour stops whose
// mission sends it, read from the mission files. Styles: aot-site/locals.css.

/** The robots in a stop's mission file are named by TF2's map name. */
function stopsOf(robot: Local): boolean[] {
	const maps = robotMaps(robot.id);
	return STOPS.map((stop) => maps.includes(STOP_MAPS[stop.id] ?? ""));
}

function Card({ robot }: { robot: Local }) {
	const at = stopsOf(robot);
	const count = at.filter(Boolean).length;
	return (
		<div className="aot-lineup__card" key={robot.id}>
			<p className="aot-lineup__kind" data-kind={robot.kind}>
				{robot.kind}
			</p>
			<h3 className="aot-lineup__name">{robot.name}</h3>
			<p className="aot-lineup__body">{robot.body}</p>
			<p className="aot-lineup__where">
				{count > 0
					? `On the tour at ${count} of ${STOPS.length} stops`
					: "Not on this tour. It comes when a mission sends one."}
			</p>
			<ol className="aot-lineup__stops">
				{STOPS.map((stop, index) => (
					<li data-on={at[index] ? "" : undefined} key={stop.id}>
						<a href={`#stop-${stop.id}`}>
							<b aria-hidden>{index + 1}</b>
							{stop.name}
							<span className="aot-sr">
								{at[index] ? ": sent here" : ": not sent here"}
							</span>
						</a>
					</li>
				))}
			</ol>
		</div>
	);
}

export function AotLocals() {
	const [picked, setPicked] = useState(FIRST_LOCAL);
	const robot = LOCALS.find((item) => item.id === picked) ?? LOCALS[0];
	if (!robot) {
		return null;
	}

	return (
		<section
			aria-labelledby="locals-title"
			className="aot-section aot-arrive aot-lineup"
		>
			<div className="aot-lineup__head">
				<p className="aot-kicker">And now</p>
				<h2 className="aot-h2" id="locals-title">
					Meet the locals
				</h2>
				<p className="aot-lineup__lede">
					The robots you know from the Mann Co. depots made the trip. Pick one
					off the wave bar and it steps out. Yes, it is looking at you. It is
					not personal.
				</p>
			</div>

			<div className="aot-lineup__stage">
				<div className="aot-lineup__bay">
					<img
						alt=""
						className="aot-lineup__horde"
						decoding="async"
						height={690}
						loading="lazy"
						src="/assets/tf2/art/gray-horde.webp"
						width={885}
					/>
				</div>
				<div
					className="aot-lineup__spot"
					data-kind={robot.kind}
					style={{ "--tall": robot.tall } as CSSProperties}
				>
					<RobotStage
						classId={robot.id}
						className="aot-lineup__robot"
						fallbackSrc={`/assets/robots/${robot.icon}.png`}
						key={robot.id}
						label={robot.name}
						modelUrl={robot.model}
						voice={robot.id}
					/>
				</div>
				<p aria-hidden className="aot-lineup__stamp">
					Now arriving
				</p>
				<p aria-hidden className="aot-lineup__hint">
					Drag to turn it. <span data-for="mouse">Click</span>
					<span data-for="touch">Tap</span> for a spin.
				</p>
			</div>

			<div aria-label="Pick a robot" className="aot-wavebar" role="group">
				{LOCALS.map((item, index) => (
					<button
						aria-label={item.name}
						aria-pressed={item.id === robot.id}
						data-giant={item.kind === "Giant" ? "" : undefined}
						data-name={item.name}
						key={item.id}
						onClick={() => {
							setPicked(item.id);
							robotSays(item.id, "pick");
						}}
						style={{ "--i": index } as CSSProperties}
						type="button"
					>
						<Image
							alt=""
							height={64}
							loading="lazy"
							src={`/assets/robots/${item.icon}.png`}
							unoptimized
							width={64}
						/>
					</button>
				))}
			</div>

			<div aria-live="polite" className="aot-lineup__file">
				<Card robot={robot} />
			</div>
		</section>
	);
}
