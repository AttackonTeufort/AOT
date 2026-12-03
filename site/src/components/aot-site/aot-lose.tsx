import type { CSSProperties } from "react";

import { LOSE_RULES, type LoseRule } from "./aot-war-facts";

// "Five ways to lose a wave": how RED loses on each kind of map, one sticker
// card each with a small inked drawing that comes alive on hover. The map's
// own ways to win a round are off on an AOT map, so these are the only ones.
// Styles: aot-site/lose.css.

const INK = "#1d1512";

function Art({ art }: { art: LoseRule["art"] }) {
	const common = {
		stroke: INK,
		strokeLinejoin: "round" as const,
		strokeWidth: 4,
	};
	switch (art) {
		case "intel":
			return (
				<g className="aot-lose__move">
					<path d="M18 70 H 4 M22 56 H 8 M18 84 H 6" {...common} strokeLinecap="round" />
					<path d="M50 38 V 30 H 76 V 38" fill="none" {...common} />
					<rect fill="#c4433f" height="46" rx="5" width="70" x="28" y="38" {...common} />
					<rect fill="#e7b53b" height="10" rx="2" width="16" x="55" y="52" {...common} strokeWidth={3} />
				</g>
			);
		case "point":
			return (
				<>
					<ellipse cx="60" cy="86" fill="#7c7f86" rx="44" ry="12" {...common} />
					<path d="M60 84 V 18" {...common} />
					<path className="aot-lose__flag" d="M60 20 L 96 30 L 60 42 Z" {...common} />
				</>
			);
		case "hill":
			return (
				<>
					<path d="M6 92 C 30 50 90 50 114 92 Z" fill="#7fa645" {...common} />
					<circle cx="60" cy="34" fill="#f6ecd2" r="24" {...common} />
					<path className="aot-lose__hand" d="M60 34 V 18" {...common} strokeLinecap="round" />
					<circle cx="60" cy="34" fill={INK} r="3" />
				</>
			);
		case "cart":
			return (
				<>
					<path d="M4 94 L 116 62" {...common} />
					<g className="aot-lose__move">
						<rect fill="#5b8fb0" height="24" rx="4" transform="rotate(-16 60 66)" width="42" x="39" y="56" {...common} />
						<circle cx="60" cy="46" fill="#2a2a2a" r="15" {...common} />
						<circle cx="66" cy="40" fill="#e8853d" r="4" />
					</g>
				</>
			);
		default:
			return (
				<g className="aot-lose__move">
					<rect fill="#6b7d5a" height="26" rx="12" width="96" x="12" y="62" {...common} />
					<path d="M26 62 L 34 40 H 86 L 94 62 Z" fill="#8a9a74" {...common} />
					<rect fill="#8a9a74" height="16" rx="3" width="34" x="43" y="24" {...common} />
					{[28, 48, 68, 88].map((cx) => (
						<circle cx={cx + 4} cy="75" fill="#3b3f36" key={cx} r="6" {...common} strokeWidth={3} />
					))}
				</g>
			);
	}
}

export function AotLose() {
	return (
		<section aria-labelledby="lose-title" className="aot-section aot-lose">
			<p className="aot-kicker">Read the rules first</p>
			<h2 className="aot-h2" id="lose-title">
				Five ways to lose a wave
			</h2>
			<p className="aot-lose__lede">
				Destroy every robot and the wave is yours. Let them finish the job and
				the wave starts over. Each kind of map has its own job, and the map's
				usual ways to win are switched off.
			</p>
			<ul className="aot-lose__cards">
				{LOSE_RULES.map((rule, index) => (
					<li
						data-art={rule.art}
						key={rule.art}
						style={{ "--tilt": `${index % 2 ? 1.2 : -1.4}deg` } as CSSProperties}
					>
						<svg aria-hidden="true" className="aot-lose__art" viewBox="0 0 120 100">
							<Art art={rule.art} />
						</svg>
						<p className="aot-lose__mode">
							<span>{rule.mode}</span> {rule.where}
						</p>
						<h3>{rule.title}</h3>
						<p>{rule.body}</p>
					</li>
				))}
			</ul>
		</section>
	);
}
