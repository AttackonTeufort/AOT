// The line-up in "Meet the locals": every kind of robot the tour's missions
// send, plus the Tank. What each one does is TF2's own Mann vs. Machine
// behaviour. Where each one shows up is not written here: it is read from
// the mission files (lib/aot-data.ts, robotStops).

const MODELS = "/assets/robots/models";

export interface Local {
	body: string;
	/** The wave bar icon, in /assets/robots. A giant shares its class's icon
	 * on TF2's red tile. */
	icon: string;
	/** The id scripts/mission-locals.ts gives this kind of robot. */
	id: string;
	kind: "Robot" | "Giant" | "Special";
	/** The game's own model, played live. */
	model: string;
	name: string;
	/** How tall it stands on the stage, as a share of the stage's height. A
	 * giant stands well over a robot, as in the game, and out of the frame. */
	tall: number;
}

const ROBOT = 70;
const GIANT = 110;

export const LOCALS: Local[] = [
	{
		body: "Small, fast and first through the door. Easy to drop and hard to catch, and happy to run the bomb past you while you watch something bigger.",
		icon: "scout",
		id: "scout",
		kind: "Robot",
		model: `${MODELS}/scout.glb`,
		name: "Scouts",
		tall: ROBOT,
	},
	{
		body: "Walks straight at you and fires rockets the whole way. There are always more of them than you counted.",
		icon: "soldier",
		id: "soldier",
		kind: "Robot",
		model: `${MODELS}/soldier.glb`,
		name: "Soldiers",
		tall: ROBOT,
	},
	{
		body: "Wants to be close to you. Very close. Keep it at the far end of your gun.",
		icon: "pyro",
		id: "pyro",
		kind: "Robot",
		model: `${MODELS}/pyro.glb`,
		name: "Pyros",
		tall: ROBOT,
	},
	{
		body: "Lobs grenades over the wall you thought was cover. Pick a different wall.",
		icon: "demo",
		id: "demo",
		kind: "Robot",
		model: `${MODELS}/demo.glb`,
		name: "Demomen",
		tall: ROBOT,
	},
	{
		body: "A minigun on legs. Usually in a crowd, sometimes with a Medic attached. Deal with the Medic.",
		icon: "heavy",
		id: "heavy",
		kind: "Robot",
		model: `${MODELS}/heavy.glb`,
		name: "Heavies",
		tall: 74,
	},
	{
		body: "Builds a Sentry, and often a Teleporter that brings the next robots out much closer to you. Find the Teleporter first.",
		icon: "engineer",
		id: "engineer",
		kind: "Robot",
		model: `${MODELS}/engineer.glb`,
		name: "Engineers",
		tall: ROBOT,
	},
	{
		body: "Follows the biggest robot in the room and keeps it standing. Shoot the Medic first. Always.",
		icon: "medic",
		id: "medic",
		kind: "Robot",
		model: `${MODELS}/medic.glb`,
		name: "Medics",
		tall: ROBOT,
	},
	{
		body: "Stands a long way back with a laser dot on your head. They are not counted in the wave, so they keep coming until it ends.",
		icon: "sniper",
		id: "sniper",
		kind: "Robot",
		model: `${MODELS}/sniper.glb`,
		name: "Snipers",
		tall: ROBOT,
	},
	{
		body: "Arrives quietly, dressed as one of you, and goes for backs and Sentries. If a teammate is walking the wrong way, shoot the teammate.",
		icon: "spy",
		id: "spy",
		kind: "Robot",
		model: `${MODELS}/spy.glb`,
		name: "Spies",
		tall: ROBOT,
	},
	{
		body: "A giant that is also fast, which nobody asked for. If it has the bomb, everything else can wait.",
		icon: "scout",
		id: "scout_giant",
		kind: "Giant",
		model: `${MODELS}/scout_boss.glb`,
		name: "Giant Scouts",
		tall: GIANT,
	},
	{
		body: "Fires rockets faster than seems fair, and takes a whole team's ammo to stop. Do not stand in a group.",
		icon: "soldier",
		id: "soldier_giant",
		kind: "Giant",
		model: `${MODELS}/soldier_boss.glb`,
		name: "Giant Soldiers",
		tall: GIANT,
	},
	{
		body: "A wall of fire with a lot of health behind it. Stop it before it reaches your Sentry.",
		icon: "pyro",
		id: "pyro_giant",
		kind: "Giant",
		model: `${MODELS}/pyro_boss.glb`,
		name: "Giant Pyros",
		tall: GIANT,
	},
	{
		body: "Fills a doorway with grenades in about a second. Stay out of the doorway.",
		icon: "demo",
		id: "demo_giant",
		kind: "Giant",
		model: `${MODELS}/demo_boss.glb`,
		name: "Giant Demomen",
		tall: GIANT,
	},
	{
		body: "Huge, slow and very hard to put down, with a minigun that never needs a break. Shoot the Medic behind it first. Then run.",
		icon: "heavy_giant",
		id: "heavy_giant",
		kind: "Giant",
		model: `${MODELS}/heavy_boss.glb`,
		name: "Giant Heavies",
		tall: GIANT,
	},
	{
		// TF2 has no giant Medic model: it draws the Medic's own, larger.
		body: "A Medic with more health than most giants. Whatever it heals stays healed, so it goes down first, if you can manage it.",
		icon: "medic",
		id: "medic_giant",
		kind: "Giant",
		model: `${MODELS}/medic.glb`,
		name: "Giant Medics",
		tall: GIANT,
	},
	{
		body: "It has one job, and the job is your Engineer's Sentry. You will hear it before you see it. Move the Sentry, or say goodbye to it.",
		icon: "sentry_buster",
		id: "sentry_buster",
		kind: "Special",
		model: `${MODELS}/sentry_buster.glb`,
		name: "Sentry Busters",
		tall: 84,
	},
	{
		body: "No gun and no driver, only the bomb and a lot of armour. It keeps rolling until someone stops it.",
		icon: "tank",
		id: "tank",
		kind: "Special",
		model: `${MODELS}/tank.glb`,
		name: "Tanks",
		tall: 70,
	},
];

/** Who steps out first: a giant no other part of the page shows. */
export const FIRST_LOCAL = "soldier_giant";
