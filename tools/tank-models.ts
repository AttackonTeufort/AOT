// The outside of TF2's Tank, read out of its own model files (#98): what a
// player sees and aims at. tools/tank-hit-check.ts takes them from the
// dedicated server's tf2_misc_dir.vpk and gives the points to the test plugin
// (tests/aot_tank_hit_test.sp).
//
// A model is a .mdl (bones, hit boxes) and a .vvd (vertices). The treads and
// the bomb are models of their own whose bones follow the Tank's bones of the
// same name. A .vvd has its vertices where they were drawn, a .mdl the bones'
// matrices into their own space and their places at rest: a vertex goes
// through both. The Tank's files are drawn lying down (x to the left, y up,
// z to the front) and the game stands it up (UPRIGHT): that is where the bones
// of a Tank in play are, and the file's hull is upright already.
// Model units here: x to the front, y to the left, z up.

import { readVpk, readVpkFile, type Vpk } from "./vpk";

export type Vec = [number, number, number];
export type Vertex = { bone: number; normal: Vec; at: Vec };
/** toBone: from the drawing into the bone's space. rest: from there into the model's. Both 3x4, row by row. */
export type Bone = { name: string; parent: number; rest: number[]; toBone: number[] };
export type HitBox = { bone: number; max: Vec; min: Vec };
export type Model = { bones: Bone[]; boxes: HitBox[]; hull: { max: Vec; min: Vec }; vertices: Vertex[] };
export type Point = { at: Vec; part: number; side: number };

const FOLDER = "models/bots/boss_bot/";
export const TANK_PARTS = ["boss_tank", "tank_track_l", "tank_track_r", "bomb_mechanism"] as const;
export const SIDES = ["front", "back", "left", "right", "top"] as const;
/** Each side's axis and the way out along it. */
const OUT: [axis: number, sign: number][] = [[0, 1], [0, -1], [1, 1], [1, -1], [2, 1]];
/** Vertices on one side: the frontmost of each square this wide, and those this close behind it, are seen. */
const CELL = 12;
const DEPTH = 8;
/** How far a point is moved in from the model's outline, so a shot at it is not a shot past it. */
const INSET = 2;
/** The slant of the test's shots (AimOut in tests/aot_tank_hit_test/model.inc), along a side and from above. */
const SLANT = [0.0105, 0.0105, 0.0175] as const;
/** Where a shot starts before its point and how far behind it the test still looks. */
const SHOT = [250, -60] as const;
/** How far beside a point its shot may come in play: the ground's slope and the Tank's moving treads shift the hit boxes by less than that. */
const BESIDE = 1;

const text = (view: DataView, at: number) => {
	let end = at;
	while (view.getUint8(end) !== 0) end++;
	return new TextDecoder().decode(new Uint8Array(view.buffer, view.byteOffset + at, end - at));
};
const vec = (view: DataView, at: number): Vec => [view.getFloat32(at, true), view.getFloat32(at + 4, true), view.getFloat32(at + 8, true)];

/** From the way the files are drawn to the way the game stands the Tank. */
const UPRIGHT = [0, 0, 1, 0, 1, 0, 0, 0, 0, 1, 0, 0];

/** Bones, hit boxes and hull of a .mdl, upright. */
export function readMdl(bytes: Uint8Array): Omit<Model, "vertices"> {
	const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
	if (text(view, 0).slice(0, 4) !== "IDST") {
		throw new Error("not a .mdl");
	}
	const int = (at: number) => view.getInt32(at, true);
	const bones: Bone[] = [];
	for (let index = 0; index < int(156); index++) {
		const at = int(160) + index * 216;
		const local = turned([44, 48, 52, 56].map((off) => view.getFloat32(at + off, true)), vec(view, at + 32));
		const parent = int(at + 4);
		const host = bones[parent];
		bones.push({
			name: text(view, at + int(at)),
			parent,
			rest: chained(host ? host.rest : UPRIGHT, local),
			toBone: Array.from({ length: 12 }, (_, cell) => view.getFloat32(at + 96 + cell * 4, true)),
		});
	}
	const boxes: HitBox[] = [];
	if (int(172) > 0) {
		const set = int(176);
		for (let index = 0; index < int(set + 4); index++) {
			const at = set + int(set + 8) + index * 68;
			boxes.push({ bone: int(at), max: vec(view, at + 20), min: vec(view, at + 8) });
		}
	}
	return { bones, boxes, hull: { max: vec(view, 116), min: vec(view, 104) } };
}

/** The vertices of a .vvd, each with the bone that moves it most. */
export function readVvd(bytes: Uint8Array): Vertex[] {
	const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
	if (text(view, 0).slice(0, 4) !== "IDSV") {
		throw new Error("not a .vvd");
	}
	const vertices: Vertex[] = [];
	const start = view.getInt32(56, true);
	for (let index = 0; index < view.getInt32(16, true); index++) {
		const at = start + index * 48;
		const weights = [0, 1, 2].map((slot) => view.getFloat32(at + slot * 4, true));
		vertices.push({ at: vec(view, at + 16), bone: view.getUint8(at + 12 + weights.indexOf(Math.max(...weights))), normal: vec(view, at + 28) });
	}
	return vertices;
}

/** The 3x4 matrix of a turn (x, y, z, w) and a place. */
function turned(turn: number[], at: Vec): number[] {
	const [x, y, z, w] = turn as [number, number, number, number];
	return [
		...[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), at[0]],
		...[2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), at[1]],
		...[2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), at[2]],
	];
}

/** Two 3x4 matrices as one: first the inner, then the outer. */
export function chained(outer: number[], inner: number[]): number[] {
	const cell = (row: number, column: number) =>
		[0, 1, 2].reduce((sum, at) => sum + (outer[row * 4 + at] as number) * (inner[at * 4 + column] as number), column === 3 ? (outer[row * 4 + 3] as number) : 0);
	return [0, 1, 2].flatMap((row) => [0, 1, 2, 3].map((column) => cell(row, column)));
}

/** A place through a 3x4 matrix. */
export function through(matrix: number[], at: Vec): Vec {
	const m = matrix as [number, number, number, number, number, number, number, number, number, number, number, number];
	return [0, 4, 8].map((row) => (m[row] as number) * at[0] + (m[row + 1] as number) * at[1] + (m[row + 2] as number) * at[2] + (m[row + 3] as number)) as Vec;
}

/** The box around places. */
export function extents(places: Vec[]): { max: Vec; min: Vec } {
	const most: Vec = [-Infinity, -Infinity, -Infinity];
	const least: Vec = [Infinity, Infinity, Infinity];
	for (const at of places) {
		for (const axis of [0, 1, 2]) {
			most[axis as 0] = Math.max(most[axis as 0], at[axis as 0]);
			least[axis as 0] = Math.min(least[axis as 0], at[axis as 0]);
		}
	}
	return { max: most, min: least };
}

/** The hit boxes' corners, in the model's units. */
export const boxCorners = ({ bones, boxes }: Pick<Model, "bones" | "boxes">): Vec[] =>
	boxes.flatMap(({ bone, max, min }) =>
		[0, 1, 2, 3, 4, 5, 6, 7].map((corner) =>
			through((bones[bone] as Bone).rest, [corner & 1 ? max[0] : min[0], corner & 2 ? max[1] : min[1], corner & 4 ? max[2] : min[2]])
		)
	);

/** A part's bones where the Tank's bones of the same name put them (the Tank itself: where they are at rest). */
export function placedBones(tank: Model, part: Model): number[][] {
	const hosts = new Map(tank.bones.map((bone) => [bone.name.toLowerCase(), bone.rest]));
	const placed: number[][] = [];
	for (const { name, parent, rest } of part.bones) {
		const host = hosts.get(name.toLowerCase());
		const before = part.bones[parent];
		const moved = placed[parent];
		placed.push(host ?? (before && moved ? chained(chained(moved, inverse(before.rest)), rest) : rest));
	}
	return placed;
}

/** The matrix back. */
function inverse(matrix: number[]): number[] {
	const cell = (row: number, column: number) => matrix[column * 4 + row] as number;
	return [0, 1, 2].flatMap((row) => [cell(row, 0), cell(row, 1), cell(row, 2), -[0, 1, 2].reduce((sum, at) => sum + cell(row, at) * (matrix[at * 4 + 3] as number), 0)]);
}

/** The part's vertices on the Tank. */
export function onTank(tank: Model, part: Model): Vec[] {
	const matrices = placedBones(tank, part).map((placed, bone) => chained(placed, (part.bones[bone] as Bone).toBone));
	return part.vertices.map(({ at, bone }) => through(matrices[bone] as number[], at));
}

/**
 * Points on the outside, up to each per part and side: a vertex counts for a
 * side when nothing of any part lies clearly in front of it there.
 */
export function outsidePoints(parts: Vec[][], each: number): Point[] {
	const { max, min } = extents(parts.flat());
	const points: Point[] = [];
	for (const [side, [axis, sign]] of OUT.entries()) {
		const across = [0, 1, 2].filter((other) => other !== axis) as [number, number];
		const cell = (at: Vec) => across.map((other) => Math.floor(at[other as 0] / CELL)).join(",");
		const front = new Map<string, number>();
		for (const at of parts.flat()) {
			const depth = at[axis as 0] * sign;
			front.set(cell(at), Math.max(front.get(cell(at)) ?? -Infinity, depth));
		}
		for (const [part, places] of parts.entries()) {
			const seen = new Map<string, Vec>();
			for (const at of places) {
				if (at[axis as 0] * sign >= (front.get(cell(at)) as number) - DEPTH) seen.set(at.map((value) => value.toFixed(1)).join(","), at);
			}
			const sorted = [...seen.values()].sort((a, b) => Math.floor(a[across[0] as 0] / CELL) - Math.floor(b[across[0] as 0] / CELL) || a[across[1] as 0] - b[across[1] as 0]);
			const count = Math.min(each, sorted.length);
			for (let index = 0; index < count; index++) {
				const at = [...(sorted[Math.floor(((index + 0.5) * sorted.length) / count)] as Vec)] as Vec;
				for (const other of across) {
					at[other as 0] = Math.min(Math.max(at[other as 0], min[other as 0] + INSET), max[other as 0] - INSET);
				}
				points.push({ at, part, side });
			}
		}
	}
	return points;
}

/** Whether the way between two places meets a box. */
function meets(from: Vec, to: Vec, { max, min }: Pick<HitBox, "max" | "min">): boolean {
	let first = 0;
	let last = 1;
	for (const axis of [0, 1, 2] as const) {
		const way = to[axis] - from[axis] || 1e-9;
		const ends = [(min[axis] - from[axis]) / way, (max[axis] - from[axis]) / way];
		first = Math.max(first, Math.min(...ends));
		last = Math.min(last, Math.max(...ends));
	}
	return first <= last;
}

/** The points at the edge of the hit boxes in the Tank's own file or outside them, where a shot meets none: TF2 lets a bullet there pass at any size. */
export function outsideHitBoxes(tank: Model, points: Point[]): Point[] {
	const boxes = tank.boxes.map((box) => ({ back: inverse((tank.bones[box.bone] as Bone).rest), box }));
	return points.filter(({ at, side }) => {
		const [axis, sign] = OUT[side] as [number, number];
		const across = [0, 1, 2].filter((other) => other !== axis);
		const places = [at, ...across.flatMap((moved) => [-BESIDE, BESIDE].map((by) => at.map((value, other) => value + (other === moved ? by : 0)) as Vec))];
		return places.some((place) => {
			const [from, to] = SHOT.map((far) => place.map((value, other) => value + far * (other === axis ? sign : (SLANT[other] as number))) as Vec) as [Vec, Vec];
			return !boxes.some(({ back, box }) => meets(through(back, from), through(back, to), box));
		});
	});
}

const has = (vpk: Vpk, path: string) => vpk.entries.get(path);

/** The Tank and its parts out of the server's tf2_misc_dir.vpk. Throws when a file is not in it. */
export function readTankModels(vpkPath: string): Model[] {
	const vpk = readVpk(vpkPath);
	return TANK_PARTS.map((name) => {
		const mdl = has(vpk, `${FOLDER}${name}.mdl`);
		const vvd = has(vpk, `${FOLDER}${name}.vvd`);
		if (!mdl || !vvd) {
			const there = [...vpk.entries.keys()].filter((path) => path.startsWith(FOLDER) && /tank|bomb/.test(path));
			throw new Error(`no ${name}${mdl ? ".vvd" : ".mdl"} in ${vpkPath}; it has ${there.join(", ") || "nothing of the Tank"}`);
		}
		return { ...readMdl(readVpkFile(vpk, mdl)), vertices: readVvd(readVpkFile(vpk, vvd)) };
	});
}
