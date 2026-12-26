"use client";

import { type CSSProperties, useEffect, useRef, useState } from "react";

import { prefersReducedMotion } from "@/lib/reduced-motion";

import { BLU_CAN, BLU_CANT, CARRIER_LEVELS } from "./aot-war-facts";

// "Join the robots": humans on BLU. A chat line to switch sides, then the
// bomb carrier's three levels on a meter the visitor can run (the game's 35
// seconds, played five times faster), then what a human on BLU can and
// cannot do. Styles: aot-site/blu.css.

const FULL = CARRIER_LEVELS.at(-1)?.after ?? 35;
/** Game seconds per real second on the meter. */
const SPEED = 5;

function BombMeter() {
	const [held, setHeld] = useState(0);
	const [carrying, setCarrying] = useState(false);
	const frame = useRef(0);

	useEffect(() => {
		if (!carrying) {
			return;
		}
		if (prefersReducedMotion()) {
			setHeld(FULL);
			return;
		}
		let last = performance.now();
		const tick = (now: number) => {
			const step = ((now - last) / 1000) * SPEED;
			last = now;
			setHeld((value) => Math.min(FULL, value + step));
			frame.current = requestAnimationFrame(tick);
		};
		frame.current = requestAnimationFrame(tick);
		return () => cancelAnimationFrame(frame.current);
	}, [carrying]);

	const level = CARRIER_LEVELS.filter((item) => held >= item.after).length;
	const toggle = () => {
		if (carrying) {
			setCarrying(false);
			setHeld(0);
		} else {
			setHeld(0);
			setCarrying(true);
		}
	};

	return (
		<div className="aot-bomb" data-level={level}>
			<div className="aot-bomb__head">
				<p className="aot-bomb__title">Carry the bomb</p>
				<p aria-live="polite" className="aot-bomb__clock">
					{carrying ? `${Math.floor(held)} s held` : "Not carried"}
				</p>
			</div>
			<div
				aria-label={`Carrier level ${level} of 3`}
				className="aot-bomb__track"
				role="img"
				style={{ "--held": held / FULL } as CSSProperties}
			>
				<span className="aot-bomb__fill" />
				<span aria-hidden className="aot-bomb__icon" />
			</div>
			<ol className="aot-bomb__levels">
				{CARRIER_LEVELS.map((item, index) => (
					<li
						data-on={level > index ? "" : undefined}
						key={item.title}
						style={{ "--at": item.after / FULL } as CSSProperties}
					>
						<span className="aot-bomb__num">{index + 1}</span>
						<span className="aot-bomb__name">{item.title}</span>
						<span className="aot-bomb__buff">{item.buff}</span>
						<span className="aot-bomb__when">after {item.after} s</span>
					</li>
				))}
			</ol>
			<button className="aot-btn aot-btn--paper aot-bomb__go" onClick={toggle} type="button">
				{carrying ? "Drop it" : "Pick up the bomb"}
			</button>
		</div>
	);
}

export function AotBlu() {
	return (
		<section aria-labelledby="blu-title" className="aot-section aot-blu" id="blu">
			<div className="aot-blu__intro">
				<p className="aot-kicker">Tired of defending?</p>
				<h2 className="aot-h2" id="blu-title">
					Join the robots
				</h2>
				<p className="aot-blu__lede">
					On servers in mixed mode you can walk out with the robots. RED always
					keeps at least one defender. Everywhere else all humans play one side:
					type !side to vote for the other.
				</p>
				<dl aria-label="Type in chat" className="aot-blu__chat">
					<div>
						<dt>!blu</dt>
						<dd>walks you out with the robots</dd>
					</div>
					<div>
						<dt>!red</dt>
						<dd>takes you home to RED</dd>
					</div>
				</dl>
			</div>

			<BombMeter />

			<div className="aot-blu__rules">
				<div>
					<h3>On BLU you can</h3>
					<ul>
						{BLU_CAN.map((item) => (
							<li key={item}>{item}</li>
						))}
					</ul>
				</div>
				<div data-cant="">
					<h3>But you can't</h3>
					<ul>
						{BLU_CANT.map((item) => (
							<li key={item}>{item}</li>
						))}
					</ul>
				</div>
			</div>
		</section>
	);
}
