import { PlayOrEnlistLink } from "@/components/enlist-cta";
import { FINE_PRINT } from "./aot-facts";

// The end of the page: the fine print, where to play and the footer. The
// robots' line-up is aot-locals.tsx.

export function AotFinePrint() {
	return (
		<section aria-labelledby="fine-title" className="aot-section aot-fine">
			<h2 className="aot-h2 aot-h2--small" id="fine-title">
				The fine print
			</h2>
			<div className="aot-fine__list">
				{FINE_PRINT.map((item, index) => (
					<details
						className="aot-fine__item motion-details"
						key={item.q}
						open={index === 0}
					>
						<summary>{item.q}</summary>
						<p>{item.a}</p>
					</details>
				))}
			</div>
		</section>
	);
}

export function AotJoin() {
	return (
		<section aria-labelledby="join-title" className="aot-section aot-join">
			<p className="aot-kicker">Your ride is here</p>
			<h2 className="aot-h2" id="join-title">
				Report to Teufort
			</h2>
			<p className="aot-join__lede">
				Find a server running the tour, or put it on yours. Renown runs it
				every night.
			</p>
			<PlayOrEnlistLink
				className="aot-btn aot-btn--go"
				enlistLabel="Play it on Renown"
				playLabel="Play it on Renown"
			/>
		</section>
	);
}

export function AotFooter() {
	return (
		<footer className="aot-foot">
			{/* One colour: black by day, white by night (the fill is in closing.css). */}
			<span
				aria-label="Attack on Teufort"
				className="aot-foot__logo"
				role="img"
			/>
			<p>
				Attack on Teufort and Renown are fan projects and are not affiliated
				with Valve Corporation. Team Fortress, the Team Fortress logo and all
				related art are trademarks of Valve Corporation.
			</p>
		</footer>
	);
}
