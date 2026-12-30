// The words and pictures of the Attack on Teufort page, in one place so the
// parts stay short. Facts about the mode follow the game-modes docs page
// (the game-modes page of the Renown docs, "AOT routes inside the pool").

import { AOT_CATALOGUE } from "@/lib/aot-data";
import { VANILLA_MAPS } from "@/lib/vanilla-maps";

const MAP_ART = "/assets/maps";
/** Map shots from the TF2 wiki, for the maps whose repo picture is an overview. */
const AOT_ART = "/assets/aot";

// The site is static files with no image optimizer: pictures ship at the
// size they are in public/, so there is no quality or width to set.

/** A stop photo's small copy (540 tall, "-card.webp" beside it) for the
 * header's postcards and title letters, which never show the full size. */
export function cardPhoto(photo: string): string {
	return photo.replace(/\.webp$/, "-card.webp");
}

/** A stop photo's middle copy (1280 wide, "-mid.webp" beside it): a sharp
 * phone screen needs no more, and it is half the size (#121). */
export function midPhoto(photo: string): string {
	return photo.replace(/\.webp$/, "-mid.webp");
}

export interface TourStop {
	body: string;
	/** Where the photo's best part is, for crops. */
	focus: string;
	id: string;
	lead: string;
	/** The game mode the map was built for. */
	mode: string;
	modeShort: "CTF" | "CP" | "KOTH" | "PL";
	name: string;
	/** Short tour notes under the text. */
	notes: [string, string][];
	photo: string;
}

export const STOPS: TourStop[] = [
	{
		body: "Two forts, one bridge, and a sewer nobody talks about. The robots have heard a lot about the bridge. They would like to cross it, preferably over you.",
		focus: "62% 40%",
		id: "2fort",
		lead: "Our first stop on the tour.",
		mode: "Capture the Flag",
		modeShort: "CTF",
		name: "2Fort",
		notes: [
			["Built for", "Capture the Flag"],
			["Tanks", "None. This map has no track."],
		],
		photo: `${MAP_ART}/ctf_2fort.webp`,
	},
	{
		body: "Sun, dust and a train yard in the middle. Five control points, which the robots have counted twice. They are not here for the points.",
		focus: "50% 45%",
		id: "badlands",
		lead: "The dustiest stop in the desert.",
		mode: "Control Points",
		modeShort: "CP",
		name: "Badlands",
		notes: [
			["Built for", "Five control points"],
			["Tanks", "None. This map has no track."],
		],
		photo: `${AOT_ART}/badlands.webp`,
	},
	{
		body: "Molten metal on tap and a river of slag through the middle. The robots call it a spa. Do not join them in the water.",
		focus: "50% 50%",
		id: "foundry",
		lead: "Where Teufort keeps its fire.",
		mode: "Control Points",
		modeShort: "CP",
		name: "Foundry",
		notes: [
			["Built for", "Five control points"],
			["Tanks", "None. This map has no track."],
		],
		photo: `${AOT_ART}/foundry.webp`,
	},
	{
		body: "One hill, one point and snow on every roof. The robots do not feel the cold. They do not feel much of anything, which is why they keep coming up the hill.",
		focus: "30% 50%",
		id: "viaduct",
		lead: "Mind the drop on the way up.",
		mode: "King of the Hill",
		modeShort: "KOTH",
		name: "Viaduct",
		notes: [
			["Built for", "King of the Hill"],
			["Tanks", "None. This map has no track."],
		],
		photo: `${AOT_ART}/viaduct.webp`,
	},
	{
		body: "The only stop on the tour with a cart track, and the steepest climb. The robots push the cart all the way up the mountain. Stop them before the top.",
		focus: "50% 45%",
		id: "upward",
		lead: "Last stop, and the steepest.",
		mode: "Payload",
		modeShort: "PL",
		name: "Upward",
		notes: [
			["Built for", "Payload"],
			["Tanks", "When the mission sends one."],
		],
		photo: `${MAP_ART}/pl_upward.webp`,
	},
];

/** The title's letters, each with a stop's scene inside it. */
export const TITLE_LETTERS: { letter: string; photo: string; at: string }[] = [
	{ at: "62% 30%", letter: "T", photo: `${MAP_ART}/ctf_2fort.webp` },
	{ at: "40% 40%", letter: "E", photo: `${AOT_ART}/badlands.webp` },
	{ at: "50% 50%", letter: "U", photo: `${AOT_ART}/foundry.webp` },
	{ at: "45% 35%", letter: "F", photo: `${AOT_ART}/viaduct.webp` },
	{ at: "55% 40%", letter: "O", photo: `${MAP_ART}/pl_upward.webp` },
	{ at: "30% 40%", letter: "R", photo: `${MAP_ART}/ctf_2fort.webp` },
	{ at: "70% 45%", letter: "T", photo: `${AOT_ART}/badlands.webp` },
];

export interface Lookout {
	/** Shown after this stop. */
	after: string;
	/** A cut-out render of the game's own robot model, shown until the live
	 * model is in (or for good, without WebGL). It is the live stage's own
	 * picture of the robot at rest: as tall as the stage, which is 124% of
	 * the robot's box, and as wide as the robot reaches either side of the
	 * middle. */
	art: string;
	/** The render's pixel size, as [width, height]. */
	artSize: [number, number];
	/** The box the robot stands in on the page, as [width, height]: its body.
	 * A gun held out to the side reaches past it. */
	box: [number, number];
	body: string;
	id: string;
	kicker: string;
	/** The game's own robot model, played live: it idles, breathes and turns. */
	model: string;
	name: string;
	/** Whose lines it says when spun, with sound on (lib/aot-sound.ts). */
	voice: string;
}

export const LOOKOUTS: Lookout[] = [
	{
		after: "2fort",
		// The giant robot Heavy from the game model (robots/models/heavy_boss.glb).
		art: "/assets/robots/renders/heavy_giant.webp",
		artSize: [698, 1062],
		box: [493, 918],
		body: "Huge, slow and very hard to put down, with a minigun that never needs a break. Shoot the Medic behind it first. Then run.",
		id: "giant",
		kicker: "Watch out for",
		model: "/assets/robots/models/heavy_boss.glb",
		name: "Giant Heavies",
		voice: "heavy_giant",
	},
	{
		after: "badlands",
		art: "/assets/robots/renders/sentry_buster.webp",
		artSize: [532, 1028],
		box: [589, 1062],
		body: "It has one job, and the job is your Engineer's Sentry. You will hear it before you see it. Move the Sentry, or say goodbye to it.",
		id: "buster",
		kicker: "Listen for the",
		model: "/assets/robots/models/sentry_buster.glb",
		name: "Sentry Buster",
		voice: "sentry_buster",
	},
	{
		after: "viaduct",
		art: "/assets/robots/renders/tank.webp",
		artSize: [842, 682],
		box: [956, 675],
		body: "It comes only to payload maps, when a mission sends one, and rides the cart's track to the end. On every other map AOT keeps Tanks out. On this tour, that means Upward.",
		id: "tank",
		kicker: "Stand clear of the",
		model: "/assets/robots/models/tank.glb",
		name: "Tank",
		voice: "tank",
	},
];

export const FINE_PRINT: { q: string; a: string }[] = [
	{
		a: `Every map built into TF2, all ${VANILLA_MAPS.length} of them. 2Fort, Badlands, Foundry, Viaduct and Upward have a mission written for them. Each time a map loads, it starts with a random mission it can run. On any map, players can switch to any of ${AOT_CATALOGUE.everyMap} missions by vote or with !mission.`,
		q: "Which maps are on the tour?",
	},
	{
		a: "Yes. Any Mann vs. Machine mission works, Valve's or your own. List it in a map's file and AOT fits it to the map as it loads.",
		q: "Can I bring my own missions?",
	},
	{
		a: "No, only payload maps, and only when the mission sends one. The Tank follows the cart's track. On every other map AOT keeps Tanks out. Of the tour's maps, only Upward can get one.",
		q: "Do Tanks come to every map?",
	},
	{
		a: "A giant too wide for a spawn room door shrinks until it fits and grows back outside. A robot stuck in its spawn room for 30 seconds is moved outside. If two moves do not help, it is removed so the wave can end.",
		q: "What if a robot gets stuck in its spawn?",
	},
	{
		a: "On 2Fort they go for RED's intel, the way they go for the hatch at a depot. On other maps they go for the point, the hill or the cart. With nothing to go for, they come for a RED merc.",
		q: "Where do the robots go on maps without a bomb hatch?",
	},
	{
		a: "No. Every built-in map runs as it is, and the robots walk out of BLU's spawn room. A map only gets a file when you want a mission of its own on it, or robot spawns placed by hand: stand on the spot and save it with sm_aot_spawn.",
		q: "Does a map need a file to join?",
	},
	{
		a: "Most TF2 maps ship without the road map the robots walk by. AOT draws it the first time such a map loads on an empty server. That takes a few minutes, and it happens once.",
		q: "Why did a map take a few minutes to start the first time?",
	},
];
