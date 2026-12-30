"use client";

import { type CSSProperties, Fragment, useEffect, useState } from "react";

import { AOT_CATALOGUE, AOT_ROUTES } from "@/lib/aot-data";
import { docsUrl } from "@/lib/site";
import { AotCount } from "./aot-count";
import {
	codeOf,
	kindsOf,
	mapKinds,
	TF_WIKI_URL,
	VANILLA_MAPS,
	type VanillaMap,
} from "@/lib/vanilla-maps";

// "Next stops": a station departures board of every map built into TF2, each
// with its picture from the Team Fortress Wiki (lib/vanilla-maps.ts). The
// maps with a mission written for them carry a green ticket; every other map
// starts with a random mission each time it loads. Filter by kind of map, find one by name, sort
// by newest or by name; the board shows a dozen until asked for more. The kind
// and order are kept for the next visit, and with the name searched for they
// are in the address, so Back and a shared link show the same board.
// Styles: aot-site/board.css.

/** Cards shown at first, and added by each "show more". */
const FIRST = 12;
const MORE = 24;

/** The maps a tour mission is written for. */
const OWN = new Set(AOT_ROUTES.map((route) => route.mapId));

const yearOf = (map: VanillaMap) => (map.added ? map.added.slice(0, 4) : "");

/** The year of the newest map: its maps wear a "New" sticker. */
const NEW_YEAR = VANILLA_MAPS.reduce(
	(latest, map) => (yearOf(map) > latest ? yearOf(map) : latest),
	""
);

const KINDS = mapKinds(VANILLA_MAPS);

/** "Thunder Mountain" and "ctf_thundermountain" both match "thunderm". */
const plain = (text: string) => text.toLowerCase().replace(/[^a-z0-9]/g, "");

type Sort = "new" | "name";

type Choice = { kind: string; query: string; sort: Sort };

const EVERY_MAP: Choice = { kind: "all", query: "", sort: "new" };

/** Where this browser keeps the kind and order. */
const SAVED = "aot-board";

/** A choice from the address or from storage, without what the board does not have. */
const checked = (kind: unknown, sort: unknown, query: string): Choice => ({
	kind: KINDS.some((entry) => entry.key === kind) ? String(kind) : "all",
	query,
	sort: sort === "name" ? "name" : "new",
});

/** What the address asks for, else what was chosen on the last visit. */
function readChoice(): Choice {
	const link = new URLSearchParams(window.location.search);
	if (link.has("kind") || link.has("sort") || link.has("q")) {
		return checked(link.get("kind"), link.get("sort"), link.get("q") ?? "");
	}
	try {
		const saved = JSON.parse(window.localStorage.getItem(SAVED) ?? "null") as Partial<Choice> | null;
		return checked(saved?.kind, saved?.sort, "");
	} catch {
		return EVERY_MAP;
	}
}

/** Keeps a choice in the address, and its kind and order for the next visit. */
function keepChoice(choice: Choice) {
	const url = new URL(window.location.href);
	const parts = { kind: choice.kind, q: choice.query.trim(), sort: choice.sort };
	for (const [key, value] of Object.entries(parts)) {
		if (value === "" || value === "all" || value === "new") {
			url.searchParams.delete(key);
		} else {
			url.searchParams.set(key, value);
		}
	}
	try {
		window.localStorage.setItem(SAVED, JSON.stringify({ kind: choice.kind, sort: choice.sort }));
		window.history.replaceState(window.history.state, "", url);
	} catch {
		// No storage, or too many address changes at once: the board still works.
	}
}

/** Maps with their own mission lead; then newest first, or by name. */
function order(sort: Sort) {
	return (a: VanillaMap, b: VanillaMap) =>
		Number(OWN.has(b.map)) - Number(OWN.has(a.map)) ||
		(sort === "new" ? (b.added ?? "").localeCompare(a.added ?? "") : 0) ||
		a.name.localeCompare(b.name) ||
		a.map.localeCompare(b.map);
}

function Card({ index, map }: { index: number; map: VanillaMap }) {
	const own = OWN.has(map.map);
	const fresh = !own && NEW_YEAR !== "" && yearOf(map) === NEW_YEAR;
	return (
		<li
			data-own={own ? "" : undefined}
			style={{ "--i": index % FIRST } as CSSProperties}
		>
			{/* The link's name is its own words (kind, sticker, name, file,
			    year), so what a voice user reads off the card is what it answers to. */}
			<a
				href={map.wikiUrl}
				rel="noreferrer"
				target="_blank"
			>
				{map.image ? (
					<img
						alt=""
						decoding="async"
						draggable={false}
						height={map.imageHeight ?? undefined}
						loading="lazy"
						src={map.image}
						width={map.imageWidth ?? undefined}
					/>
				) : null}
				<span className="aot-board__kind">{codeOf(map)}</span>
				{own ? (
					<span className="aot-board__tag" data-tag="own">
						Own mission
					</span>
				) : null}
				{fresh ? (
					<span className="aot-board__tag" data-tag="new">
						New
					</span>
				) : null}
				<span className="aot-board__label">
					<span className="aot-board__name">{map.name}</span>
					<span className="aot-board__file">
						{map.map.split("_").map((part, place) => (
							<Fragment key={`${place}-${part}`}>
								{place > 0 ? (
									<>
										_<wbr />
									</>
								) : null}
								{part}
							</Fragment>
						))}
					</span>
					<span className="aot-board__year">{yearOf(map)}</span>
				</span>
				<span className="aot-sr">Opens the Team Fortress Wiki.</span>
			</a>
		</li>
	);
}

export function AotBoard() {
	const [choice, setChoice] = useState(EVERY_MAP);
	const [count, setCount] = useState(FIRST);
	const { kind, query, sort } = choice;

	// After the first paint: the page is built without an address or storage.
	useEffect(() => setChoice(readChoice()), []);

	const wanted = plain(query);
	const maps = VANILLA_MAPS.filter(
		(map) =>
			(kind === "all" || kindsOf(map).includes(kind)) &&
			(wanted === "" ||
				plain(map.name).includes(wanted) ||
				plain(map.map).includes(wanted))
	).sort(order(sort));
	const shown = maps.slice(0, count);
	const left = maps.length - shown.length;

	const total = VANILLA_MAPS.length;
	const own = VANILLA_MAPS.filter((map) => OWN.has(map.map)).length;
	const fresh = VANILLA_MAPS.filter((map) => yearOf(map) === NEW_YEAR).length;
	const kindLabel = KINDS.find((entry) => entry.key === kind)?.label;

	const pick = (change: Partial<Choice>) => {
		const next = { ...choice, ...change };
		setChoice(next);
		setCount(FIRST);
		keepChoice(next);
	};

	return (
		<section aria-labelledby="board-title" className="aot-section aot-board">
			<div className="aot-board__intro">
				<div className="aot-board__words">
					<p className="aot-kicker">Now calling at every map</p>
					<h2 className="aot-h2" id="board-title">
						Next stops
					</h2>
					<p className="aot-board__lede">
						Every map built into TF2 is a stop, from the 2007 originals to
						this year's arrivals. {own} have a mission written for them.
						Each map load starts a random mission. On any of them,
						players vote for one of {AOT_CATALOGUE.everyMap} missions, AOT's
						and Valve's.
					</p>
					<a className="aot-btn aot-btn--paper" href={docsUrl("/docs/missions")}>
						Write a mission
					</a>
				</div>
				<ul className="aot-board__stats">
					<li>
						<b>
							<AotCount value={total} />
						</b>
						<span>maps on the board</span>
					</li>
					<li>
						<b>
							<AotCount value={own} />
						</b>
						<span>with their own mission</span>
					</li>
					<li>
						<b>
							<AotCount value={fresh} />
						</b>
						<span>new in {NEW_YEAR}</span>
					</li>
				</ul>
			</div>

			<div className="aot-board__panel">
				<div className="aot-board__bar">
					<input
						aria-label="Find a map by name"
						className="aot-board__find"
						onChange={(event) => pick({ query: event.target.value })}
						placeholder="Find a map"
						type="search"
						value={query}
					/>
					<div aria-label="Order" className="aot-board__sort" role="group">
						<button
							aria-pressed={sort === "new"}
							onClick={() => pick({ sort: "new" })}
							type="button"
						>
							Newest
						</button>
						<button
							aria-pressed={sort === "name"}
							onClick={() => pick({ sort: "name" })}
							type="button"
						>
							A to Z
						</button>
					</div>
				</div>
				<div aria-label="Kind of map" className="aot-board__tabs" role="group">
					<button
						aria-pressed={kind === "all"}
						onClick={() => pick({ kind: "all" })}
						type="button"
					>
						All <i>{total}</i>
					</button>
					{KINDS.map((entry) => (
						<button
							aria-pressed={kind === entry.key}
							key={entry.key}
							onClick={() => pick({ kind: entry.key })}
							title={entry.label}
							type="button"
						>
							{entry.code}{" "}
							<i>
								{VANILLA_MAPS.filter((map) => kindsOf(map).includes(entry.key)).length}
							</i>
						</button>
					))}
				</div>
				<p aria-live="polite" className="aot-board__count">
					{maps.length} {maps.length === 1 ? "map" : "maps"}
					{kindLabel ? `, ${kindLabel}` : ""}
					{query.trim() ? `, matching "${query.trim()}"` : ""}
				</p>
				{maps.length ? (
					<ol className="aot-board__cards" key={`${kind}-${sort}`}>
						{shown.map((map, index) => (
							<Card index={index} key={map.map} map={map} />
						))}
					</ol>
				) : (
					<p className="aot-board__none">
						No map by that name. Try fewer letters, or another kind of map.
					</p>
				)}
				<div className="aot-board__foot">
					{left > 0 ? (
						<button
							className="aot-board__more"
							onClick={() => setCount(count + MORE)}
							type="button"
						>
							Show {Math.min(MORE, left)} more
						</button>
					) : null}
					{left > MORE ? (
						<button
							className="aot-board__more"
							onClick={() => setCount(maps.length)}
							type="button"
						>
							Show all {maps.length}
						</button>
					) : null}
					{count > FIRST && maps.length > FIRST ? (
						<button
							className="aot-board__more"
							onClick={() => setCount(FIRST)}
							type="button"
						>
							Show fewer
						</button>
					) : null}
					<a
						className="aot-board__credit"
						href={TF_WIKI_URL}
						rel="noreferrer"
						target="_blank"
					>
						Map pictures from the Team Fortress Wiki
					</a>
				</div>
			</div>
		</section>
	);
}
