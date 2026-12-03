"use client";

import { type CSSProperties, useState } from "react";

import { AOT_MAP_FILES, type AotMapFile } from "@/lib/aot-data";
import { docsUrl } from "@/lib/site";

// "Next stops": a station departures board of every map file AOT ships. The
// five that run a mission today are boarding; the rest already have their
// robot spawns placed and wait for someone to write them a mission. Filter
// by kind of map; the board shows a dozen until asked for all.
// Styles: aot-site/board.css.

const KINDS: Record<string, string> = {
	arena: "Arena",
	cp: "CP",
	ctf: "CTF",
	koth: "KOTH",
	pl: "PL",
};

/** Version tails map makers add: _rc6, _b18, _final1, _v4, _a2. */
const VERSION = /^(rc\d*\w*|b\d+\w*|final\d*|v\d+\w*|a\d+\w*)$/;

/** "cp_snakewater_final1" reads as "Snakewater". */
function mapName(map: string): string {
	const [, ...words] = map.split("_");
	const kept = words.filter((word) => !VERSION.test(word));
	return (kept.length ? kept : words)
		.map((word) => word.charAt(0).toUpperCase() + word.slice(1))
		.join(" ");
}

const kindOf = (map: string) => map.split("_")[0] ?? "";

const SHOWN = 12;

function Row({ file, index }: { file: AotMapFile; index: number }) {
	const boarding = file.missions > 0;
	return (
		<li data-boarding={boarding ? "" : undefined} style={{ "--i": index } as CSSProperties}>
			<span className="aot-board__kind">{KINDS[kindOf(file.map)] ?? "Map"}</span>
			<span className="aot-board__name">{mapName(file.map)}</span>
			<span className="aot-board__file">{file.map}</span>
			<span className="aot-board__status">
				{boarding ? "Boarding" : "Needs a mission"}
			</span>
		</li>
	);
}

export function AotBoard() {
	const [kind, setKind] = useState("all");
	const [all, setAll] = useState(false);
	const files = [...AOT_MAP_FILES]
		.filter((file) => kind === "all" || kindOf(file.map) === kind)
		.sort((a, b) => Number(b.missions > 0) - Number(a.missions > 0));
	const shown = all ? files : files.slice(0, SHOWN);
	const boarding = AOT_MAP_FILES.filter((file) => file.missions > 0).length;
	const waiting = AOT_MAP_FILES.length - boarding;
	const doors = AOT_MAP_FILES.reduce((sum, file) => sum + file.spawns, 0);

	return (
		<section aria-labelledby="board-title" className="aot-section aot-board">
			<div className="aot-board__intro">
				<p className="aot-kicker">Coming soon to a map near you</p>
				<h2 className="aot-h2" id="board-title">
					Next stops
				</h2>
				<p className="aot-board__lede">
					{AOT_MAP_FILES.length} maps already have a ticket. {boarding} run a
					mission today. The other {waiting} have their map file and wait for
					a mission. Write one, and the map joins the tour.
				</p>
				<ul className="aot-board__stats">
					<li>
						<b>{boarding}</b>
						<span>boarding now</span>
					</li>
					<li>
						<b>{waiting}</b>
						<span>need a mission</span>
					</li>
					<li>
						<b>{doors}</b>
						<span>robot doors marked</span>
					</li>
				</ul>
				<a className="aot-btn aot-btn--paper" href={docsUrl("/docs/missions")}>
					Write a mission
				</a>
			</div>

			<div className="aot-board__panel">
				<div aria-label="Kind of map" className="aot-board__tabs" role="group">
					{["all", ...Object.keys(KINDS)].map((key) => (
						<button
							aria-pressed={kind === key}
							key={key}
							onClick={() => {
								setKind(key);
								setAll(false);
							}}
							type="button"
						>
							{key === "all" ? "All" : KINDS[key]}
						</button>
					))}
				</div>
				<p aria-hidden className="aot-board__heads">
					<span>Kind</span>
					<span>Destination</span>
					<span>Status</span>
				</p>
				<ol aria-live="polite" className="aot-board__rows" key={kind}>
					{shown.map((file, index) => (
						<Row file={file} index={index} key={file.map} />
					))}
				</ol>
				{files.length > SHOWN ? (
					<button className="aot-board__more" onClick={() => setAll(!all)} type="button">
						{all ? "Show fewer" : `Show all ${files.length}`}
					</button>
				) : null}
			</div>
		</section>
	);
}
