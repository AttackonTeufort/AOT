import type { CSSProperties } from "react";

import { LOSE_MAPS, LOSE_RULES, type LoseRule } from "./aot-war-facts";

// "Five ways to lose a wave": how RED loses on each kind of map, one card
// each. A card is a shot of its map from the TF2 wiki (public/maps/large), edge to
// edge, fading dark under the words. On top sits TF2's own painted art for
// that game mode, from the wiki (Gamemode_ctf, _cp, _koth, _payload). TF2 has
// no painting of the Tank, so its card uses the wiki's render of the in-game
// Tank. The map's own ways to win a round are off on an AOT map, so these are
// the only ones. Art: public/assets/tf2/modes. Styles: aot-site/lose.css.

const ART: Record<LoseRule["art"], string> = {
	cart: "payload",
	hill: "koth",
	intel: "ctf",
	point: "cp",
	tank: "tank",
};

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
						<img
							alt=""
							aria-hidden="true"
							className="aot-lose__map"
							decoding="async"
							draggable={false}
							loading="lazy"
							src={`/maps/large/${LOSE_MAPS[rule.art]}.webp`}
						/>
						<div aria-hidden="true" className="aot-lose__art">
							<img
								alt=""
								decoding="async"
								draggable={false}
								loading="lazy"
								// 77 px tall on a phone: the small copy is enough (#121).
								sizes="(max-width: 460px) 100px, 300px"
								src={`/assets/tf2/modes/${ART[rule.art]}.webp`}
								srcSet={`/assets/tf2/modes/${ART[rule.art]}-small.webp 340w, /assets/tf2/modes/${ART[rule.art]}.webp 520w`}
							/>
						</div>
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
