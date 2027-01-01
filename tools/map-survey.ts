// Reads a TF2 map's .bsp and says what AOT would do with it, without a
// server: its game mode, where the robots would come out, what they would
// walk to, and what is there for RED. The rules are the plugin's own
// (scripting/aot/spawns.inc, objective.inc, core.inc), so the answer is what
// a server would do when the map loads.
//
// Used by the agent tools (tools/agent/).

import { existsSync } from "node:fs";
import { join } from "node:path";

import { type BspEntity, type BspFile, entityValue, parseVector, readBsp } from "./bsp";
import type { MapFile } from "./map-files";

type Vector = [number, number, number];
const RED = 2;
const BLU = 3;
/** The most robot spawn points AOT copies for another spawn name (spawns.inc AOT_MAX_SPAWN_COPIES). */
const MAX_SPAWN_COPIES = 16;
/** Units a point may sit outside a spawn room's box and still count as in it. */
const ROOM_SLACK = 16;

export type SpawnPoint = { origin: Vector; yaw: number; /** The spawn room it is in, from 1; 0 when in none. */ room: number };

export type RobotSpawns = {
	/** In plain words, where the robots come from and why. */
	explanation: string;
	/** Hand-placed points of the map's file that are used. */
	handPlaced: number;
	points: SpawnPoint[];
	/** How many different spawn rooms the points are in. */
	rooms: number;
	/** "map": the map has spawnbot points of its own; "blu": BLU's spawn points; "none": nowhere. */
	source: "map" | "blu" | "none";
};

export type MapSurvey = {
	controlPoints: { name: string; origin: Vector | null; owner: "red" | "blu" | "none" }[];
	/** How many entities of each class that matters to AOT the map has. */
	entities: Record<string, number>;
	flags: { name: string; origin: Vector | null; team: "red" | "blu" | "none"; type: number }[];
	/** What the robots walk to: RED's intel, the payload cart, the hill, the next control point, or a RED player. */
	goal: "intel" | "cart" | "hill" | "point" | "player";
	/** "normal": AOT runs it; "mvm": Mann vs. Machine already, never changed; "unplayable": menu, item test and training maps. */
	kind: "normal" | "mvm" | "unplayable";
	map: string;
	/** The game modes the map's entities show. */
	modes: string[];
	/** Units from the robots' spawn points to RED's nearest spawn point; null when either side has none. */
	nearestRedSpawn: number | null;
	notes: string[];
	payload: { trackNodes: number; carts: number };
	problems: string[];
	red: { resupplyCabinets: number; spawnPoints: number };
	robotSpawns: RobotSpawns;
	/** Stages of a map played in rounds (team_control_point_round). */
	rounds: number;
};

/** "mvm_" maps are Mann vs. Machine already (core.inc IsAotMvmMapName). */
export const isMvmMap = (map: string) => map.toLowerCase().startsWith("mvm_");
/** Maps nobody plays a match on (core.inc IsAotUnplayableMapName). */
export const isUnplayableMap = (map: string) => /^(?:background|tr_)/i.test(map) || map.toLowerCase() === "itemtest";

export function mapKind(map: string): MapSurvey["kind"] {
	return isMvmMap(map) ? "mvm" : isUnplayableMap(map) ? "unplayable" : "normal";
}

const value = (entity: BspEntity, key: string) => entityValue(entity, key) ?? "";
const whole = (entity: BspEntity, key: string) => Number.parseInt(value(entity, key), 10) || 0;
const ofClass = (bsp: BspFile, classname: string) => bsp.entities.filter((entity) => entity.classname.toLowerCase() === classname);
const team = (number: number): "red" | "blu" | "none" => (number === RED ? "red" : number === BLU ? "blu" : "none");

/** The yaw of an entity's "angles" ("pitch yaw roll"). */
function yawOf(entity: BspEntity): number {
	const angles = parseVector(entityValue(entity, "angles"));
	return angles ? angles[1] : 0;
}

type Room = { maxs: Vector; mins: Vector };

/** The boxes of the map's spawn rooms (func_respawnroom brush models). */
function spawnRooms(bsp: BspFile): Room[] {
	const rooms: Room[] = [];
	for (const entity of ofClass(bsp, "func_respawnroom")) {
		const index = /^\*(\d+)$/.exec(value(entity, "model"))?.[1];
		const model = index === undefined ? undefined : bsp.models[Number(index)];
		if (model) {
			// A brush entity's box is its model's, moved by the entity's origin.
			const at = parseVector(entityValue(entity, "origin")) ?? [0, 0, 0];
			const moved = (corner: Vector) => corner.map((part, axis) => part + (at[axis] ?? 0)) as Vector;
			rooms.push({ maxs: moved(model.maxs), mins: moved(model.mins) });
		}
	}
	return rooms;
}

function roomOf(origin: Vector, rooms: readonly Room[]): number {
	const inside = (room: Room) => origin.every((part, axis) => part >= (room.mins[axis] ?? 0) - ROOM_SLACK && part <= (room.maxs[axis] ?? 0) + ROOM_SLACK);
	return rooms.findIndex(inside) + 1;
}

const distance = (a: Vector, b: Vector) => Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);

/**
 * BLU's control point in the round AOT has TF2 play first: of the rounds with
 * the highest priority, the first between a point of BLU's and another one
 * (SettleAotFirstRound in spawn_pick.inc). "" on a map without such a round.
 */
function firstRoundPoint(bsp: BspFile, bluePoints: ReadonlySet<string>): string {
	let best = "";
	let bestPriority = -1;
	for (const round of ofClass(bsp, "team_control_point_round")) {
		const names = value(round, "cpr_cp_names").split(/\s+/).filter(Boolean);
		const mine = names.filter((name) => bluePoints.has(name)).at(-1);
		const priority = whole(round, "cpr_priority");
		if (mine !== undefined && names.some((name) => !bluePoints.has(name)) && priority > bestPriority) {
			best = mine;
			bestPriority = priority;
		}
	}
	return best;
}

/**
 * Where the robots come out, by the rule of spawns.inc: the map's own
 * "spawnbot" points when it has them; otherwise the hand-placed spawnbot
 * points of the map's file together with BLU's spawn points: those of the
 * round played first on a map with rounds (round_bluespawn), else the ones
 * no control point unlocks, then those of a point BLU holds at the start,
 * then all of them. A map whose spawn points belong to no team but to the
 * holder of their control point (tc_hydro) gets those of the BLU point
 * in the round played first, and without rounds those of the BLU point
 * farthest from RED's points. "blu" lines under [starts] in the map's file
 * take the place of all of these.
 */
function findRobotSpawns(bsp: BspFile, file: MapFile | null): RobotSpawns {
	const starts = (file?.starts ?? []).filter((spawn) => spawn.name === "blu");
	const rooms = spawnRooms(bsp);
	const point = (origin: Vector, yaw: number): SpawnPoint => ({ origin, room: roomOf(origin, rooms), yaw });
	const bluePoints = new Set(
		ofClass(bsp, "team_control_point")
			.filter((entity) => whole(entity, "point_default_owner") === BLU && value(entity, "targetname") !== "")
			.map((entity) => value(entity, "targetname"))
	);
	const pointOrigins = new Map<string, Vector>();
	const redPoints: Vector[] = [];
	for (const entity of ofClass(bsp, "team_control_point")) {
		const origin = parseVector(entityValue(entity, "origin"));
		if (origin === null) continue;
		if (value(entity, "targetname") !== "") pointOrigins.set(value(entity, "targetname"), origin);
		if (whole(entity, "point_default_owner") === RED) redPoints.push(origin);
	}
	const own: SpawnPoint[] = [];
	const home: SpawnPoint[] = [];
	const later: { owner: string; point: SpawnPoint }[] = [];
	// Spawn points of no team that go with whoever holds their control point.
	const ownerless: { owner: string; point: SpawnPoint }[] = [];
	// BLU's spawn points of each round, and the round with the highest priority.
	const perRound = new Map<string, SpawnPoint[]>();
	const priority = (round: string) =>
		Math.max(0, ...ofClass(bsp, "team_control_point_round").filter((entity) => value(entity, "targetname") === round).map((entity) => whole(entity, "cpr_priority")));
	const seen = new Set<string>();
	for (const entity of ofClass(bsp, "info_player_teamspawn")) {
		const origin = parseVector(entityValue(entity, "origin"));
		if (origin === null) continue;
		const here = point(origin, yawOf(entity));
		const key = origin.join(" ");
		const team = whole(entity, "TeamNum");
		const owner = value(entity, "controlpoint");
		const round = value(entity, "round_bluespawn");
		if (round !== "") perRound.set(round, [...(perRound.get(round) ?? []), here]);
		if (value(entity, "targetname") === "spawnbot") {
			own.push(here);
		} else if (whole(entity, "StartDisabled") !== 0 || seen.has(key)) {
			continue;
		} else if (team === BLU) {
			seen.add(key);
			if (owner === "") home.push(here);
			else later.push({ owner, point: here });
		} else if (team === 0 && owner !== "" && round === "") {
			seen.add(key);
			ownerless.push({ owner, point: here });
		}
	}
	const summary = (points: SpawnPoint[], source: RobotSpawns["source"], handPlaced: number, explanation: string): RobotSpawns => ({
		explanation,
		handPlaced,
		points,
		rooms: new Set(points.map((spawn) => spawn.room).filter((room) => room > 0)).size,
		source,
	});
	if (own.length > 0) {
		return summary(own, "map", 0, `the map has ${own.length} spawnbot points of its own, which AOT keeps as they are; spawnbot lines in the map's file are left out`);
	}
	const placed = (file?.spawns ?? []).filter((spawn) => spawn.name === "spawnbot").map((spawn) => point(spawn.origin, spawn.yaw));
	const first = [...perRound.keys()].sort((a, b) => priority(b) - priority(a))[0];
	// BLU's own points are used up to the limit (PushAotSpawn in spawns.inc), lines of the map's file all.
	const limit = starts.length > 0 ? starts.length : MAX_SPAWN_COPIES;
	let from = first === undefined ? home : (perRound.get(first) ?? []);
	let which = first === undefined ? "BLU's spawn points that no control point unlocks" : `BLU's spawn points of ${first}, the round played first`;
	if (starts.length > 0) {
		from = starts.map((spawn) => point(spawn.origin, spawn.yaw));
		which = "the [starts] points of the map's file, in place of BLU's spawn points";
	}
	if (from.length === 0) {
		from = later.filter((spawn) => bluePoints.has(spawn.owner)).map((spawn) => spawn.point);
		which = "the spawn points of the control points BLU holds at the start";
	}
	if (from.length === 0) {
		from = later.map((spawn) => spawn.point);
		which = "every BLU spawn point, as none belongs to a point BLU holds at the start";
	}
	if (from.length === 0) {
		// The rooms of BLU's point in the round played first, else of the BLU point farthest from RED's points.
		const settled = firstRoundPoint(bsp, bluePoints);
		const played = ownerless.some((spawn) => spawn.owner === settled);
		let best = played ? settled : "";
		let bestScore = -1;
		for (const owner of played ? [] : new Set(ownerless.map((spawn) => spawn.owner))) {
			const at = pointOrigins.get(owner);
			if (!bluePoints.has(owner) || at === undefined) continue;
			const score = Math.min(1e9, ...redPoints.map((red) => distance(at, red)));
			if (score > bestScore) {
				bestScore = score;
				best = owner;
			}
		}
		from = ownerless.filter((spawn) => spawn.owner === best).map((spawn) => spawn.point);
		which = `the spawn points of ${best}, ${played ? "BLU's control point in the round played first" : "the BLU control point farthest from RED's"}, whose holder owns them`;
	}
	from = from.slice(0, limit);
	const points = [...placed, ...from];
	if (points.length === 0) {
		return summary([], "none", 0, "the map has no spawnbot points and no BLU spawn points: place spawnbot points by hand in the map's file, or the robots have nowhere to come from");
	}
	const hand = placed.length > 0 ? `${placed.length} hand-placed spawnbot points of the map's file and ` : "";
	const copies = points.length > MAX_SPAWN_COPIES ? `; other spawn names get copies of the first ${MAX_SPAWN_COPIES}` : "";
	return summary(points, "blu", placed.length, `the robots come from ${hand}${from.length} of ${which}${copies}`);
}

/** The game modes a map's entities show, in the words TF2 uses. */
function findModes(bsp: BspFile, flags: MapSurvey["flags"]): string[] {
	const has = (classname: string) => ofClass(bsp, classname).length > 0;
	const carts = ofClass(bsp, "team_train_watcher").length;
	const modes: string[] = [];
	if (has("tf_logic_mann_vs_machine")) modes.push("Mann vs. Machine");
	if (has("tf_logic_arena")) modes.push("Arena");
	if (has("tf_logic_koth")) modes.push("King of the Hill");
	if (carts > 1) modes.push("Payload Race");
	else if (carts === 1) modes.push("Payload");
	if (has("tf_logic_player_destruction")) modes.push("Player Destruction");
	if (has("tf_logic_robot_destruction")) modes.push("Robot Destruction");
	if (has("passtime_logic")) modes.push("PASS Time");
	if (flags.some((flag) => flag.type === 0) && modes.length === 0) modes.push("Capture the Flag");
	if (has("team_control_point") && !has("tf_logic_koth") && !has("tf_logic_arena") && carts === 0) modes.push("Control Points");
	if (has("tf_logic_medieval")) modes.push("Medieval");
	return modes;
}

/** What the robots walk to (objective.inc, robot_goal.inc). */
function findGoal(bsp: BspFile, flags: MapSurvey["flags"]): MapSurvey["goal"] {
	// RED's intel, or a bomb that is not RED's, is carried like MvM's bomb.
	if (flags.some((flag) => (flag.type === 0 && flag.team === "red") || (flag.type >= 1 && flag.type <= 3 && flag.team !== "red"))) {
		return "intel";
	}
	if (ofClass(bsp, "team_train_watcher").length > 0) return "cart";
	if (ofClass(bsp, "tf_logic_koth").length > 0) return "hill";
	return ofClass(bsp, "team_control_point").length > 0 ? "point" : "player";
}

const GOALS: Record<MapSurvey["goal"], string> = {
	cart: "the robots walk to the payload cart (an invisible marker follows it)",
	hill: "the robots walk to the hill (an invisible marker sits on it)",
	intel: "the robots go for RED's intel and carry it home like Mann vs. Machine's bomb",
	player: "the map has no objective AOT knows, so the robots walk to a RED player, another one every aot_marker_interval seconds",
	point: "the robots walk to the next control point BLU may capture (an invisible marker sits on it)",
};

/** The classes counted for the survey: what AOT reads, changes or is stopped by. */
const COUNTED = [
	"info_player_teamspawn",
	"func_respawnroom",
	"func_respawnroomvisualizer",
	"func_regenerate",
	"func_door",
	"team_control_point",
	"team_control_point_round",
	"trigger_capture_area",
	"item_teamflag",
	"func_capturezone",
	"team_train_watcher",
	"path_track",
	"func_tracktrain",
	"tf_logic_koth",
	"tf_logic_arena",
	"func_nobuild",
];

/** Reads a map's entities and says what AOT would do with the map. file is the map's own file, when it has one. */
export function surveyBsp(map: string, bsp: BspFile, file: MapFile | null): MapSurvey {
	const flags = ofClass(bsp, "item_teamflag").map((entity) => ({
		name: value(entity, "targetname"),
		origin: parseVector(entityValue(entity, "origin")),
		team: team(whole(entity, "TeamNum")),
		type: whole(entity, "GameType"),
	}));
	const controlPoints = ofClass(bsp, "team_control_point").map((entity) => ({
		name: value(entity, "targetname"),
		origin: parseVector(entityValue(entity, "origin")),
		owner: team(whole(entity, "point_default_owner")),
	}));
	const robotSpawns = findRobotSpawns(bsp, file);
	const redSpawns = ofClass(bsp, "info_player_teamspawn")
		.filter((entity) => whole(entity, "TeamNum") === RED && whole(entity, "StartDisabled") === 0)
		.map((entity) => parseVector(entityValue(entity, "origin")))
		.filter((origin): origin is Vector => origin !== null);
	const gaps = robotSpawns.points.flatMap((spawn) => redSpawns.map((red) => distance(spawn.origin, red)));
	const goal = findGoal(bsp, flags);
	const kind = mapKind(map);
	const rounds = ofClass(bsp, "team_control_point_round").length;
	const cabinets = ofClass(bsp, "func_regenerate").filter((entity) => whole(entity, "TeamNum") !== BLU).length;

	const problems: string[] = [];
	const notes: string[] = [];
	if (kind === "mvm") notes.push("an mvm_ map is Mann vs. Machine already: AOT never changes it");
	if (kind === "unplayable") notes.push("AOT leaves this map alone: nobody plays a match on it");
	if (kind === "normal") {
		if (robotSpawns.source === "none") problems.push(robotSpawns.explanation);
		if (redSpawns.length === 0) notes.push("every RED spawn point starts switched off and the map turns them on stage by stage: check in the game that the defenders spawn");
		notes.push(GOALS[goal]);
		if (robotSpawns.rooms > 1) {
			notes.push(`the robots would come out of ${robotSpawns.rooms} different spawn rooms: check that each one leads to the objective`);
		}
		if (rounds > 1) notes.push(`the map is played in ${rounds} stages: a stage of the map can turn spawn points off, which AOT switches back on for the robots`);
		if (cabinets === 0) notes.push("RED has no resupply cabinet, so there is nowhere for an upgrade station: players cannot buy upgrades");
	}
	return {
		controlPoints,
		entities: Object.fromEntries(COUNTED.map((classname) => [classname, ofClass(bsp, classname).length] as const).filter(([, count]) => count > 0)),
		flags,
		goal,
		kind,
		map,
		modes: findModes(bsp, flags),
		nearestRedSpawn: gaps.length > 0 ? Math.round(Math.min(...gaps)) : null,
		notes,
		payload: { carts: ofClass(bsp, "team_train_watcher").length, trackNodes: ofClass(bsp, "path_track").length },
		problems,
		red: { resupplyCabinets: cabinets, spawnPoints: redSpawns.length },
		robotSpawns,
		rounds,
	};
}

/** A map's .bsp and navigation mesh in a TF2 maps folder; null for a file that is not there. */
export function findMapFiles(map: string, mapsDir: string): { bsp: string | null; nav: string | null } {
	const at = (extension: string) => {
		const path = join(mapsDir, `${map}.${extension}`);
		return existsSync(path) ? path : null;
	};
	return { bsp: at("bsp"), nav: at("nav") };
}

/** Reads the map's .bsp from a TF2 maps folder and surveys it. Throws when the folder has no such map. */
export async function surveyMap(map: string, mapsDir: string, file: MapFile | null): Promise<MapSurvey & { nav: boolean }> {
	const found = findMapFiles(map, mapsDir);
	if (found.bsp === null) {
		throw new Error(`${join(mapsDir, `${map}.bsp`)} is not there: name the map as its file is named, without .bsp`);
	}
	const survey = surveyBsp(map, await readBsp(found.bsp), file);
	if (survey.kind === "normal" && found.nav === null) {
		survey.notes.push(`there is no navigation mesh (${map}.nav): AOT makes it the first time the map loads on an empty server (aot_nav_generate 1), which takes a few minutes, once`);
	}
	return { ...survey, nav: found.nav !== null };
}

/** The entities of a map that match a class and a targetname (either may be left out), each as its key and value pairs. */
export function filterEntities(bsp: BspFile, classname: string, targetname: string): BspEntity[] {
	const wantedClass = classname.toLowerCase();
	return bsp.entities.filter(
		(entity) =>
			(wantedClass === "" || (wantedClass.endsWith("*") ? entity.classname.toLowerCase().startsWith(wantedClass.slice(0, -1)) : entity.classname.toLowerCase() === wantedClass)) &&
			(targetname === "" || value(entity, "targetname") === targetname)
	);
}
