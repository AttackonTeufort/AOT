"use client";

import { type CSSProperties, useEffect, useState } from "react";

import { prefersReducedMotion } from "@/lib/reduced-motion";
import { useTabSlide } from "@/lib/use-tab-slide";

import { RIG_STEPS } from "./aot-war-facts";

// "How Teufort becomes a battlefield": a blueprint of any normal map, BLU's
// spawn on the left, RED's fort on the right, with five numbered pins where
// AOT rigs it. Point at or tap a pin (or a tab below) and its step reads out
// beside the drawing; the part of the map it touches lights up. Robots march
// the route while motion is allowed. On a phone the cards slide with the
// finger (lib/tab-slide.ts). Styles: aot-site/blueprint.css.

const STEP_IDS = RIG_STEPS.map((step) => step.id);

/** The robots' road, BLU's door to RED's intel. */
const ROUTE =
	"M178 236 C 250 236 268 176 340 176 L 470 176 C 540 176 560 206 612 206";

function Drawing({ active, moving }: { active: string; moving: boolean }) {
	const lit = (id: string) => (active === id ? "is-lit" : undefined);
	return (
		<svg aria-hidden="true" className="aot-bp__draw" viewBox="0 0 800 360">
			{/* The ground and a river under the bridge. */}
			<path className="aot-bp__line aot-bp__faint" d="M20 300 H780" />
			<path
				className="aot-bp__line aot-bp__faint"
				d="M330 300 C 360 340 440 340 470 300"
			/>

			{/* 1: the switch, on a pole over the map. */}
			<g className={lit("switch")}>
				<path className="aot-bp__line" d="M402 120 V 88" />
				<rect className="aot-bp__line" height="44" rx="6" width="70" x="367" y="44" />
				<path className="aot-bp__line aot-bp__thick" d="M388 80 L 412 52" />
				<text className="aot-bp__note" x="446" y="62">
					MVM: ON
				</text>
			</g>

			{/* BLU's spawn: a block with its door (2). */}
			<g className={lit("door")}>
				<rect className="aot-bp__line" height="150" rx="4" width="140" x="30" y="150" />
				<path className="aot-bp__line" d="M30 150 L 100 112 L 170 150" />
				<rect className="aot-bp__line aot-bp__fill" height="62" rx="3" width="34" x="136" y="238" />
				<text className="aot-bp__note" x="46" y="190">
					BLU SPAWN
				</text>
			</g>

			{/* 5: a giant that shrinks to get through, and a clock on idlers. */}
			<g className={lit("moving")}>
				<rect className="aot-bp__line" height="46" rx="8" width="30" x="206" y="254" />
				<rect className="aot-bp__line aot-bp__fill" height="28" rx="6" width="18" x="246" y="272" />
				<path className="aot-bp__line" d="M216 246 L 252 264" strokeDasharray="4 5" />
				<circle className="aot-bp__line" cx="300" cy="270" r="16" />
				<path className="aot-bp__line" d="M300 260 V 270 L 308 276" />
			</g>

			{/* The bridge between the forts. */}
			<path className="aot-bp__line" d="M330 186 H 470 M330 200 H 470" />
			<path className="aot-bp__line aot-bp__faint" d="M350 200 V 300 M450 200 V 300" />

			{/* RED's fort, with the intel (3) and the resupply cabinet (4). */}
			<rect className="aot-bp__line" height="170" rx="4" width="170" x="600" y="130" />
			<path className="aot-bp__line" d="M600 130 V 104 H 620 V 130 M750 130 V 104 H 770 V 130" />
			<text className="aot-bp__note" x="612" y="286">
				RED FORT
			</text>
			<g className={lit("target")}>
				<rect className="aot-bp__line aot-bp__fill" height="26" rx="3" width="38" x="618" y="194" />
				<path className="aot-bp__line" d="M630 194 V 188 H 644 V 194" />
			</g>
			<g className={lit("shop")}>
				<rect className="aot-bp__line aot-bp__fill" height="56" rx="3" width="40" x="700" y="234" />
				<path className="aot-bp__line" d="M708 250 H 732 M708 262 H 732 M708 274 H 732" />
			</g>

			{/* The robots' road, marched while it is lit. */}
			<path className="aot-bp__route" d={ROUTE} />
			{moving
				? [0, 1, 2, 3].map((n) => (
						<circle className="aot-bp__bot" key={n} r="7">
							<animateMotion
								begin={`${-n * 1.1}s`}
								dur="4.4s"
								path={ROUTE}
								repeatCount="indefinite"
							/>
						</circle>
					))
				: null}
		</svg>
	);
}

export function AotBehind() {
	const [active, setActive] = useState(RIG_STEPS[0].id);
	const [moving, setMoving] = useState(false);
	useEffect(() => setMoving(!prefersReducedMotion()), []);
	const slide = useTabSlide({ onTab: setActive, tab: active, tabs: STEP_IDS });

	return (
		<section aria-labelledby="behind-title" className="aot-section aot-behind">
			<p className="aot-kicker">Meanwhile, behind the scenes</p>
			<h2 className="aot-h2" id="behind-title">
				How Teufort becomes a battlefield
			</h2>
			<p className="aot-behind__lede">
				Five things happen in the second a map loads. Pick a pin.
			</p>

			<div className="aot-bp">
				<div className="aot-bp__sheet">
					<div className="aot-bp__map">
					<Drawing active={active} moving={moving} />
					{RIG_STEPS.map((item, n) => (
						<button
							aria-label={`${n + 1}: ${item.title}`}
							aria-pressed={item.id === active}
							className="aot-bp__pin"
							key={item.id}
							onClick={() => slide.to(item.id)}
							onFocus={() => slide.to(item.id)}
							onPointerEnter={(event) =>
								event.pointerType === "mouse" && slide.to(item.id)
							}
							style={
								{
									"--x": `${(item.pin[0] / 800) * 100}%`,
									"--y": `${(item.pin[1] / 360) * 100}%`,
								} as CSSProperties
							}
							type="button"
						>
							{n + 1}
						</button>
					))}
					</div>
					<p aria-hidden className="aot-bp__stamp">
						Any normal map
					</p>
				</div>

				<div className="aot-bp__frame" ref={slide.frame}>
					<div>
						{RIG_STEPS.map((step, n) =>
							slide.panes.includes(step.id) ? (
								<div data-pane={step.id} key={step.id}>
									<div aria-live="polite" className="aot-bp__card">
										<p className="aot-bp__tag">
											<span>{n + 1}</span> {step.tag}
										</p>
										<h3>{step.title}</h3>
										<p>{step.body}</p>
									</div>
								</div>
							) : null,
						)}
					</div>
				</div>
			</div>

			<ol aria-label="The five steps" className="aot-bp__tabs">
				{RIG_STEPS.map((item, n) => (
					<li key={item.id}>
						<button
							aria-pressed={item.id === active}
							data-tab={item.id}
							onClick={() => slide.to(item.id)}
							type="button"
						>
							<span>{n + 1}</span> <em>{item.title}</em>
						</button>
					</li>
				))}
				<li aria-hidden className="aot-bp__mark" ref={slide.mark} />
			</ol>
		</section>
	);
}
