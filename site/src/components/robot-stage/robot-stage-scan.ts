// A robot's scan on the card: TF2's combat stand only breathes, so the stage
// turns the torso as one block (arms and weapon ride along, the grip never
// opens) and the head looks a little further than the gun.
//
// The stand itself is the game's own and is left alone: each model's clip is
// its Stand sequence as the engine poses it, read out of the game files. A
// stand that leans, such as the Soldier's into his launcher, leans here too.

import type * as Three from "three";

/** The robot scan: [bone, share of the turn, is the head]. The three spine
 * bones split the torso's turn so the waist does not kink. */
const SCAN_BONES: [string, number, boolean][] = [
	["bip_spine_1", 0.3, false],
	["bip_spine_2", 0.3, false],
	["bip_spine_3", 0.4, false],
	["bip_head", 1, true],
];
/** How far the torso turns each way, and the head beyond it, in radians. */
const SCAN_TORSO = 0.27;
const SCAN_HEAD = 0.3;
/** One sweep out and back takes about eleven seconds. */
const SCAN_SPEED = 0.57;

/** Squares a sine off, so a sweep rests at each end. */
function dwell(wave: number): number {
	return Math.tanh(2.4 * wave) / Math.tanh(2.4);
}

interface ScanPart {
	/** The model's upright in the bone's parent space, to turn on. */
	axis: Three.Vector3;
	base: Three.Quaternion;
	bone: Three.Object3D;
	head: boolean;
	/** The model's left-right axis in the bone's parent space, to nod on. */
	nod: Three.Vector3;
	out: Three.Quaternion;
	/** Its share of the scan's turn. */
	share: number;
}

/** Where the cursor pulls the robot's eyes, blended over the scan by weight.
 * yaw and pitch are what the torso and head add on top of the turntable. */
export interface ScanLook {
	pitch: number;
	weight: number;
	yaw: number;
}

export interface RobotScan {
	/** Turns the scan bones on top of the pose the clip just wrote. */
	update: (elapsed: number, look?: ScanLook) => void;
}

/** A model-space direction in the bone's parent space, as the bones stand. */
function inParent(
	THREE: typeof Three,
	bone: Three.Object3D,
	modelTurn: Three.Quaternion,
	direction: Three.Vector3
): Three.Vector3 {
	const parent = bone.parent?.getWorldQuaternion(new THREE.Quaternion());
	const toParent = (parent ?? new THREE.Quaternion())
		.invert()
		.multiply(modelTurn);
	return direction.clone().applyQuaternion(toParent).normalize();
}

/** The scan bones of a posed robot, turned about the model's upright. Null
 * when the model has none of them. */
export function createRobotScan(
	THREE: typeof Three,
	model: Three.Object3D,
	phase: number
): RobotScan | null {
	const up = new THREE.Vector3(0, 1, 0);
	const side = new THREE.Vector3(1, 0, 0);
	model.updateMatrixWorld(true);
	const modelTurn = model.getWorldQuaternion(new THREE.Quaternion());
	const parts: ScanPart[] = [];
	for (const [name, share, head] of SCAN_BONES) {
		const bone = model.getObjectByName(name);
		if (bone?.parent) {
			parts.push({
				axis: inParent(THREE, bone, modelTurn, up),
				base: bone.quaternion.clone(),
				bone,
				head,
				nod: inParent(THREE, bone, modelTurn, side),
				out: bone.quaternion.clone(),
				share,
			});
		}
	}
	if (parts.length === 0) {
		return null;
	}
	const turn = new THREE.Quaternion();
	const nod = new THREE.Quaternion();
	return {
		update(elapsed, look) {
			// Dwell at each end, cross the middle briskly: a machine
			// checking its arc, not a pendulum.
			const now = elapsed * SCAN_SPEED + phase;
			const lead = look?.weight ?? 0;
			const sweep =
				(dwell(Math.sin(now)) * 0.86 + Math.sin(now * 2.7) * 0.14) *
				SCAN_TORSO;
			const glance = dwell(Math.sin(now + 0.7)) * SCAN_HEAD;
			// With the cursor about, the torso takes part of its turn and the
			// head the rest, and the head tips up or down to it.
			const body = sweep * (1 - lead) + (look?.yaw ?? 0) * 0.45 * lead;
			const head = glance * (1 - lead) + (look?.yaw ?? 0) * 0.55 * lead;
			const tip = (look?.pitch ?? 0) * lead;
			for (const part of parts) {
				// The mixer only writes a bone whose key changed, so tell
				// its fresh pose from the one this loop left last frame.
				if (!part.bone.quaternion.equals(part.out)) {
					part.base.copy(part.bone.quaternion);
				}
				// Nod the head, then turn the bone about the upright.
				part.out.copy(part.base);
				if (part.head && tip !== 0) {
					nod.setFromAxisAngle(part.nod, tip);
					part.out.premultiply(nod);
				}
				turn.setFromAxisAngle(
					part.axis,
					part.share * (part.head ? head : body)
				);
				part.out.premultiply(turn);
				part.bone.quaternion.copy(part.out);
			}
		},
	};
}
