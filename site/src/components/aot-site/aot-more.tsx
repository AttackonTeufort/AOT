import type { CSSProperties, JSX } from "react";

import { AOT_DEFAULT_MISSION, AOT_ROUTES } from "@/lib/aot-data";
import { VANILLA_MAPS } from "@/lib/vanilla-maps";

// "Also in this update": the smaller things AOT does, as a grid of tiles in
// the manner of a Valve update page's feature list. Each tile has a small
// moving picture of the thing itself: the maps rolling past, a road map
// being drawn, a giant squeezing through a door, the stuck-robot clock, the
// missions as tickets, an agent at work, the plugin's files. Every claim is
// one the plugin makes good on (the fine print says the same). Motion only
// runs when the reader allows it. Styles: aot-site/more.css.

const DIFFICULTY: Record<string, string> = {
	adv: "Advanced",
	exp: "Expert",
	int: "Intermediate",
};

/** Map pictures for the rolling wall: the newest first, two rows. */
const WALL = [...VANILLA_MAPS.filter((map) => map.image)]
	.sort((a, b) => (b.added ?? "").localeCompare(a.added ?? ""))
	.slice(0, 24);

/** The map the road crew draws on: the newest map with a picture. */
const ROAD = WALL[0];

function Wall() {
	const rows = [WALL.slice(0, 12), WALL.slice(12, 24)];
	return (
		<div aria-hidden className="aot-more__wall">
			{rows.map((row, at) => (
				<div className="aot-more__wall-row" data-dir={at % 2 ? "back" : "on"} key={row[0]?.map}>
					{/* Twice over, so the row rolls without a seam. */}
					{[...row, ...row].map((map, index) => (
						<img
							alt=""
							decoding="async"
							height={90}
							// biome-ignore lint/suspicious/noArrayIndexKey: each row is shown twice
							key={`${map.map}-${index}`}
							loading="lazy"
							src={map.image ?? ""}
							width={160}
						/>
					))}
				</div>
			))}
			<p className="aot-more__wall-count">
				<b>{VANILLA_MAPS.length}</b> maps
			</p>
		</div>
	);
}

function Roads() {
	return (
		<div aria-hidden className="aot-more__roads">
			{ROAD?.image ? <img alt="" decoding="async" loading="lazy" src={ROAD.image} /> : null}
			<span className="aot-more__mesh" />
			<p className="aot-more__roads-tag">
				Drawing roads on {ROAD?.name ?? "a new map"}
				<span className="aot-more__roads-bar">
					<i />
				</span>
			</p>
		</div>
	);
}

function Door() {
	return (
		<div aria-hidden className="aot-more__door">
			<span className="aot-more__door-frame" />
			<img
				alt=""
				className="aot-more__door-giant"
				decoding="async"
				height={1062}
				loading="lazy"
				src="/assets/robots/renders/heavy_giant.webp"
				width={698}
			/>
			<span className="aot-more__door-front" />
		</div>
	);
}

function Clock() {
	return (
		<div aria-hidden className="aot-more__clock">
			<span className="aot-more__clock-face">
				<span className="aot-more__clock-time" />
			</span>
			<span className="aot-more__clock-bot">
				<img alt="" decoding="async" height={64} loading="lazy" src="/assets/robots/scout.png" width={64} />
			</span>
		</div>
	);
}

function Tickets() {
	return (
		<ul aria-hidden className="aot-more__tickets">
			{AOT_ROUTES.map((route, index) => (
				<li key={route.popfile} style={{ "--i": index } as CSSProperties}>
					<b>{route.label}</b>
					<span>{DIFFICULTY[route.tier] ?? "Mission"}</span>
				</li>
			))}
			<li data-yours="" style={{ "--i": AOT_ROUTES.length } as CSSProperties}>
				<b>Yours here</b>
				<span>Any mission</span>
			</li>
		</ul>
	);
}

function Agent() {
	return (
		<div aria-hidden className="aot-more__chat">
			<p data-who="you">Survey pl_upward for AOT.</p>
			<p data-who="agent">
				Payload cart with 175 track nodes. 16 BLU robot spawns. Starts on a 6 wave
				mission. No problems found.
			</p>
		</div>
	);
}

function Files() {
	return (
		<ul aria-hidden className="aot-more__files">
			<li data-kind="folder">addons/sourcemod</li>
			<li data-kind="file" data-main="">
				plugins/aot.smx
			</li>
			<li data-kind="file">cfg/sourcemod/aot.cfg</li>
			<li data-kind="file">scripts/population</li>
		</ul>
	);
}

interface Feature {
	art: () => JSX.Element;
	body: string;
	id: string;
	lead: string;
	title: string;
	wide?: boolean;
}

const FEATURES: Feature[] = [
	{
		art: Wall,
		body: `All ${VANILLA_MAPS.length} maps built into TF2 run AOT the moment they load, the newest included. Five have a mission written for them. The rest run ${AOT_DEFAULT_MISSION.label}, ${AOT_DEFAULT_MISSION.waves} waves, until someone writes theirs.`,
		id: "every-map",
		lead: "Roll call",
		title: "Every map, from day one",
		wide: true,
	},
	{
		art: Roads,
		body: "Most TF2 maps ship without the road map the robots walk by. AOT draws it the first time such a map loads on an empty server. A minute or two, once.",
		id: "roads",
		lead: "Road crew",
		title: "Roads drawn on the spot",
	},
	{
		art: Door,
		body: "A giant too wide for a spawn room door shrinks until it fits, then grows back outside. The wave keeps moving.",
		id: "doors",
		lead: "Tight squeeze",
		title: "Giants fit through doors",
	},
	{
		art: Clock,
		body: "A robot still in its spawn room after a minute is removed, so the wave can end. Nobody waits on a robot that never came out.",
		id: "stragglers",
		lead: "No stragglers",
		title: "Stuck robots get cleared",
	},
	{
		art: Tickets,
		body: "Any Mann vs. Machine mission works, Valve's or your own. List it in a map's file and AOT fits it to the map as it loads.",
		id: "missions",
		lead: "Bring your own",
		title: "Any mission, any map",
	},
	{
		art: Agent,
		body: "An MCP server, a command line tool and three skills let an AI agent survey a map, write it a mission and check the pack before it reaches a server.",
		id: "agents",
		lead: "Robots helping robots",
		title: "Ready for AI agents",
		wide: true,
	},
	{
		art: Files,
		body: "AOT is one plugin for SourceMod 1.12 or newer. Any server can run it, no Renown needed, and every setting lives in one file.",
		id: "stock",
		lead: "No strings attached",
		title: "Runs on stock SourceMod",
	},
];

export function AotMore() {
	return (
		<section aria-labelledby="more-title" className="aot-section aot-more">
			<div className="aot-more__intro">
				<p className="aot-kicker">And that's not all</p>
				<h2 className="aot-h2" id="more-title">
					Also in this update
				</h2>
			</div>
			<ul className="aot-more__grid">
				{FEATURES.map((feature, index) => (
					<li
						aria-labelledby={`more-${feature.id}`}
						data-wide={feature.wide ? "" : undefined}
						key={feature.id}
						style={{ "--tilt": `${index % 2 ? 0.6 : -0.6}deg` } as CSSProperties}
					>
						<feature.art />
						<div className="aot-more__words">
							<p className="aot-more__lead">{feature.lead}</p>
							<h3 id={`more-${feature.id}`}>{feature.title}</h3>
							<p>{feature.body}</p>
						</div>
					</li>
				))}
			</ul>
		</section>
	);
}
