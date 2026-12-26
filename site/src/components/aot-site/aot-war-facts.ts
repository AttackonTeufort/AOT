// The words of the page's middle chapters: how a map is rigged (the
// blueprint), the ways a wave is lost, and mercs on BLU. Every rule here is
// the plugin's own, from the AOT README ("How a wave is won and lost",
// "Humans on BLU", "What AOT does on an AOT map").

/** A step of the blueprint, pinned where it happens on the drawing (x and y
 * in the drawing's 800 x 360 units). */
interface RigStep {
	body: string;
	id: string;
	pin: [number, number];
	tag: string;
	title: string;
}

export const RIG_STEPS: RigStep[] = [
	{
		body: "AOT turns on Mann vs. Machine while the map loads, before TF2 decides what kind of map it is.",
		id: "switch",
		pin: [340, 66],
		tag: "As the map loads",
		title: "Flip the switch",
	},
	{
		body: "Robots walk out of BLU's spawn room, or from the spots a map maker saved with one command.",
		id: "door",
		pin: [153, 212],
		tag: "BLU's spawn",
		title: "Open a robot door",
	},
	{
		body: "On 2Fort they go for RED's intel, the way they go for the hatch at a depot. Elsewhere they go for the point, the hill or the cart.",
		id: "target",
		pin: [637, 168],
		tag: "RED's base",
		title: "Give them a target",
	},
	{
		body: "Every RED resupply cabinet becomes an upgrade station.",
		id: "shop",
		pin: [720, 212],
		tag: "Resupply",
		title: "Open the shop",
	},
	{
		body: "A giant too wide for a door shrinks to fit, then grows back outside. A robot stuck in spawn is moved outside, or removed if that fails, so the wave can end.",
		id: "moving",
		pin: [236, 226],
		tag: "Every wave",
		title: "Keep it moving",
	},
];

/** How RED loses a wave, one per kind of map. */
export interface LoseRule {
	art: "intel" | "point" | "hill" | "cart" | "tank";
	body: string;
	mode: string;
	where: string;
	title: string;
}

/** The map behind each card: the tour stop where that rule bites. No tour
 * mission sends a Tank, so its card shows another payload map. Each has a
 * large copy in public/maps/large (scripts/vanilla-maps.ts). */
export const LOSE_MAPS: Record<LoseRule["art"], string> = {
	cart: "pl_upward",
	hill: "koth_viaduct",
	intel: "ctf_2fort",
	point: "cp_badlands",
	tank: "pl_badwater",
};

export const LOSE_RULES: LoseRule[] = [
	{
		art: "intel",
		body: "A robot carries RED's intelligence into BLU's capture zone and deploys it like a bomb.",
		mode: "CTF",
		title: "The intel walks out",
		where: "2Fort",
	},
	{
		art: "point",
		body: "The robots take RED's last point. The points before it are only steps on the way.",
		mode: "CP",
		title: "The last point falls",
		where: "Badlands, Foundry",
	},
	{
		art: "hill",
		body: "BLU holds the hill until its clock hits zero. Take the hill back and the clock stops.",
		mode: "KOTH",
		title: "The clock runs out",
		where: "Viaduct",
	},
	{
		art: "cart",
		body: "The robots push the cart to the end of its track. Lose, and the cart starts again at the bottom.",
		mode: "PL",
		title: "The cart gets to the top",
		where: "Upward",
	},
	{
		art: "tank",
		body: "A Tank rolls the cart's track to the end and drops its bomb. Tanks come only to payload maps.",
		mode: "PL",
		title: "A Tank gets home",
		where: "Payload maps only",
	},
];

/** The bomb carrier's levels: seconds of carrying, and what each adds. Robot
 * timers from TF2's own MvM settings, the same for a human on BLU. */
export const CARRIER_LEVELS: { after: number; buff: string; title: string }[] = [
	{ after: 5, buff: "Nearby BLU take less damage", title: "Shield" },
	{ after: 20, buff: "The carrier heals 45 a second", title: "Regen" },
	{ after: 35, buff: "Every shot crits", title: "Crits" },
];

export const BLU_CAN = [
	"Spawn with the robots",
	"Buy upgrades at BLU's cabinets",
	"Earn what RED earns",
	"Carry and deploy the bomb",
	"Grab health and ammo",
];

export const BLU_CANT = [
	"Ready up. RED starts the wave",
	"Pick up cash",
	"Fight between waves",
];
