import type { CSSProperties } from "react";

import { AotCount } from "./aot-count";
import { robotKind, stopMission } from "./aot-facts-more";

// A stop's mission, drawn like the game's own wave screen: the mission's
// name and difficulty, then a row for every wave with the robots it sends as
// TF2 wave bar tiles (grey, red for giants) and a bar for how many must
// fall. The numbers and the robots are read from the mission file
// (lib/aot-data.ts). Styles: aot-site/depth.css.

const NUMBER = new Intl.NumberFormat("en-US");

export function AotMission({ stopId }: { stopId: string }) {
	const mission = stopMission(stopId);
	if (!mission || mission.waves.length === 0) {
		return null;
	}
	const most = Math.max(...mission.waves.map((wave) => wave.robots));
	const titleId = `mission-${stopId}`;
	return (
		<section aria-labelledby={titleId} className="aot-mission">
			<div className="aot-mission__head">
				<p className="aot-mission__kicker">Tonight's mission</p>
				<h4 className="aot-mission__name" id={titleId}>
					{mission.route.label}
				</h4>
				<p className="aot-mission__meta">
					<span data-tier={mission.difficulty}>{mission.difficulty}</span>
					<span>{mission.waves.length} waves</span>
					<span>{NUMBER.format(mission.robots)} robots</span>
				</p>
			</div>
			<ol aria-label="The waves" className="aot-mission__waves">
				{mission.waves.map((wave, index) => {
					const kinds = wave.kinds.map(robotKind);
					const last = index === mission.waves.length - 1;
					return (
						<li
							data-last={last ? "" : undefined}
							// biome-ignore lint/suspicious/noArrayIndexKey: waves are in order
							key={index}
							style={{ "--n": index, "--w": wave.robots / most } as CSSProperties}
						>
							<span aria-hidden className="aot-mission__wave">
								{index + 1}
							</span>
							<span aria-hidden className="aot-mission__kinds">
								{kinds.map((kind) => (
									<span
										data-giant={kind.giant ? "" : undefined}
										key={kind.name}
										title={kind.name}
									>
										<img
											alt=""
											decoding="async"
											height={32}
											loading="lazy"
											src={`/assets/robots/${kind.icon}.png`}
											width={32}
										/>
									</span>
								))}
							</span>
							<span aria-hidden className="aot-mission__bar">
								<i />
							</span>
							<span aria-hidden className="aot-mission__count">
								{wave.robots > 0 ? <AotCount value={wave.robots} /> : "Boss"}
							</span>
							<span className="aot-sr">
								Wave {index + 1}
								{wave.robots > 0 ? `, ${wave.robots} robots` : ", a boss wave"}:{" "}
								{kinds.map((kind) => kind.name).join(", ")}.
							</span>
						</li>
					);
				})}
			</ol>
			<p className="aot-mission__note">{mission.route.objective}.</p>
		</section>
	);
}
