import { AOT_URL } from "@web/github";
import { docsUrl } from "@/lib/site";
import { Fragment } from "react";

import { HOST_FILES } from "./aot-facts-more";

// "Build your own tour": the kit for map makers, mission writers and plugin
// authors. Four tickets, each one way to extend AOT with a real piece of
// what you would write (the example pack's cp_gorge.ini and
// norm_first_contact.pop, and aot.inc's own forward), then what comes in the
// release and the way into the docs and the source. Snippets are set in the
// page's label face, not a code font.

type Line = string;

interface Ticket {
	body: string;
	file: string;
	lines: Line[];
	title: string;
}

const TICKETS: Ticket[] = [
	{
		body: "One small file per map names the missions it runs. Stand where a robot should appear and sm_aot_spawn writes the spot in. A door the robots can't use comes off the map as it loads.",
		file: "configs/aot/maps/cp_gorge.ini",
		lines: [
			"[missions]",
			"mission = cp_gorge_norm_first_contact",
			"mission = cp_gorge_adv_wormhole_wreck",
			"",
			"[spawns]",
			"spawnbot_giant = -1100 2196 -350 90",
			"",
			"[remove]",
			"class = func_respawnroomvisualizer",
		],
		title: "Add a map",
	},
	{
		body: "Any Mann vs. Machine population file works, Valve's or your own. AOT reads the spawn names it uses and fits it to the map as it loads. Name it after a template and one file serves every map.",
		file: "scripts/population/norm_first_contact.pop",
		lines: [
			"#base robot_standard.pop",
			"",
			"WaveSpawn",
			"{",
			"\tWhere spawnbot",
			"\tTotalCount 16",
			"\tTFBot { Template T_TFBot_Scout_Melee }",
			"}",
		],
		title: "Send it a mission",
	},
	{
		body: "Votes, rotations, rewards: aot.inc gives your plugin every map's missions before it loads, a mission switch mid-map, spawn points as the map is built, and its own way to lead the robots.",
		file: "scripting/my_plugin.sp",
		lines: [
			"#include <aot>",
			"",
			"public void AOT_OnMissionLoaded(",
			"\tconst char[] map, const char[] popfile)",
			"{",
			'\tPrintToChatAll("Now arriving: %s", popfile);',
			"}",
		],
		title: "Build on the API",
	},
	{
		body: "A map pack is a folder laid out like tf/. The checker reads it by the plugin's own rules and names every bad line and missing file before it reaches a server. Then anyone running AOT can drop it in.",
		file: "your terminal",
		lines: [
			"bun tools/check-maps.ts my-pack",
			"",
			"sm_aot_check cp_gorge",
			"sm_aot_mission cp_gorge_adv_wormhole_wreck",
		],
		title: "Check it, share it",
	},
];

/** How a snippet line reads: a comment, a [section], key = value, or plain. */
function lineKind(line: Line): string {
	const text = line.trim();
	if (text.startsWith(";") || text.startsWith("//")) {
		return "note";
	}
	if (/^\[.+\]$/.test(text) || text.startsWith("#")) {
		return "head";
	}
	return "";
}

/** A path that breaks after a slash where the line is too short for it. */
function FileName({ path }: { path: string }) {
	const [first, ...rest] = path.split("/");
	return (
		<>
			{first}
			{rest.map((part) => (
				<Fragment key={part}>
					/<wbr />
					{part}
				</Fragment>
			))}
		</>
	);
}

function Snippet({ lines }: { lines: Line[] }) {
	return (
		<div className="aot-kit__snip" data-copyable>
			{lines.map((line, index) => {
				const eq = line.indexOf(" = ");
				const tabs = line.match(/^\t*/)?.[0].length ?? 0;
				const text = line.slice(tabs);
				return (
					<span
						className="aot-kit__line"
						data-kind={lineKind(line) || undefined}
						// Lines repeat (blank ones), so the place is the key.
						key={index}
						style={tabs ? { paddingLeft: `${tabs * 1.2}em` } : undefined}
					>
						{eq > 0 && !lineKind(line) ? (
							<>
								<b>{line.slice(tabs, eq)}</b> = {line.slice(eq + 3)}
							</>
						) : (
							text || " "
						)}
					</span>
				);
			})}
		</div>
	);
}

export function AotBuild() {
	return (
		<section aria-labelledby="kit-title" className="aot-section aot-host">
			<p aria-hidden className="aot-host__psst">
				Psst...
			</p>
			<div className="aot-host__card aot-kit">
				<p className="aot-kicker aot-kicker--light">
					Map makers, mission writers, plugin authors
				</p>
				<h2 className="aot-host__title" id="kit-title">
					Build your own tour
				</h2>
				<p>
					Every map built into TF2 already runs missions, and every mission and rule is a file you
					can write.
				</p>

				<ol className="aot-kit__tickets">
					{TICKETS.map((ticket, index) => (
						<li className="aot-kit__ticket" key={ticket.title}>
							<div className="aot-kit__head">
								<span aria-hidden className="aot-kit__num">
									{index + 1}
								</span>
								<h3>{ticket.title}</h3>
							</div>
							<p>{ticket.body}</p>
							<figure className="aot-kit__file">
								<figcaption>
									<FileName path={ticket.file} />
								</figcaption>
								<Snippet lines={ticket.lines} />
							</figure>
						</li>
					))}
				</ol>

				<div className="aot-kit__box">
					<h3>In the box</h3>
					<ul>
						{HOST_FILES.map(([file, what]) => (
							<li key={file} title={what}>
								<FileName path={file} />
							</li>
						))}
					</ul>
				</div>

				<div className="aot-kit__go">
					<a className="aot-btn aot-btn--paper" href={docsUrl("/docs/maps")}>
						Add your first map
					</a>
					<a className="aot-kit__link" href={docsUrl("/docs/install")}>
						Set up a server
					</a>
					<a className="aot-kit__link" href={docsUrl("/docs/plugin-api")}>
						Plugin API
					</a>
					<a className="aot-kit__link" href={AOT_URL} rel="noopener">
						Source on GitHub
					</a>
				</div>
			</div>
		</section>
	);
}
