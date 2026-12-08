// A robot's scan on the card: TF2's combat stand only breathes, so the stage
// turns the torso as one block (arms and weapon ride along, the grip never
// opens) and the head looks a little further than the gun.
//
// It first stands the robot up. Several stands lean well forward from the
// hips (the Soldier's into his launcher, the Giant Heavy's over his gun), and
// on a card seen from the front that reads as a robot bent double with its
// head dropped. So the spine is pulled back to upright, the arms turned the
// other way so the weapon keeps its aim, and the head kept level.

import type * as Three from "three";

/** The robot scan: [bone, share of the turn, is the head]. The three spine
 * bones split the torso's turn so the waist does not kink. */
const SCAN_BONES: [string, number, boolean][] = [
	["bip_spine_1", 0.3, false],
	["bip_spine_2", 0.3, false],
	["bip_spine_3", 0.4, false],
	["bip_head", 1, true],
];
/** The spine bones that stand the robot up, with their share of it. */
const STAND_SPINE: [string, number][] = [
	["bip_spine_0", 0.2],
	["bip_spine_1", 0.25],
	["bip_spine_2", 0.25],
	["bip_spine_3", 0.3],
];
/** The arms hang off the top of the spine; they turn back the other way. */
const STAND_ARMS = ["bip_collar_L", "bip_collar_R"];
/** The most a robot leans forward at rest, hips to neck, in radians. TF2's
 * upright stands (Heavy, Medic, Pyro, Sniper, Spy) sit between a slight
 * lean back and about 0.13 forward, so the leaning ones come back to that. */
const LEAN_MAX = 0.1;
/** The most its head drops at rest, in radians. */
const DROOP_MAX = 0.17;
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
	/** What stands the bone up, in its parent's space. */
	fix: Three.Quaternion;
	head: boolean;
	/** The model's left-right axis in the bone's parent space, to nod on. */
	nod: Three.Vector3;
	out: Three.Quaternion;
	/** Its share of the scan's turn; none for a bone that only stands. */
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

/**
 * Stands the posed robot up and answers each bone's fix, in its parent's
 * space; the bones keep the stood-up pose. The robot faces +z, so a forward
 * lean is a turn about +x.
 */
function standUp(
	THREE: typeof Three,
	model: Three.Object3D,
	modelTurn: Three.Quaternion
): Map<Three.Object3D, Three.Quaternion> {
	const fixes = new Map<Three.Object3D, Three.Quaternion>();
	const side = new THREE.Vector3(1, 0, 0);
	const turnBack = (bone: Three.Object3D, angle: number) => {
		const fix = new THREE.Quaternion().setFromAxisAngle(
			inParent(THREE, bone, modelTurn, side),
			angle
		);
		bone.quaternion.premultiply(fix);
		bone.updateMatrixWorld(true);
		fixes.set(bone, fix.multiply(fixes.get(bone) ?? new THREE.Quaternion()));
	};
	const toModel = modelTurn.clone().invert();
	const at = (bone: Three.Object3D) =>
		bone.getWorldPosition(new THREE.Vector3()).applyQuaternion(toModel);
	const pelvis = model.getObjectByName("bip_pelvis");
	const neck = model.getObjectByName("bip_neck");
	const head = model.getObjectByName("bip_head");

	// The head's up is whichever of its own axes points most up as posed;
	// its droop is how far that tips forward.
	let headUp: Three.Vector3 | null = null;
	const droop = () => {
		if (!(head && headUp)) {
			return 0;
		}
		const turn = head.getWorldQuaternion(new THREE.Quaternion());
		const up = headUp.clone().applyQuaternion(toModel.clone().multiply(turn));
		return Math.atan2(up.z, up.y);
	};
	if (head) {
		const toHead = head
			.getWorldQuaternion(new THREE.Quaternion())
			.invert()
			.multiply(modelTurn);
		const up = new THREE.Vector3(0, 1, 0).applyQuaternion(toHead);
		const axis = [Math.abs(up.x), Math.abs(up.y), Math.abs(up.z)];
		const pick = axis.indexOf(Math.max(...axis));
		headUp = new THREE.Vector3().setComponent(pick, Math.sign(up.getComponent(pick)));
	}
	const headTarget = Math.min(droop(), DROOP_MAX);

	if (pelvis && neck) {
		// Each pass turns the spine back by what is left over; the bones
		// pivot above the hips, so it takes a few to land on LEAN_MAX.
		let total = 0;
		for (let pass = 0; pass < 8; pass++) {
			const from = at(pelvis);
			const to = at(neck);
			const over = Math.atan2(to.z - from.z, to.y - from.y) - LEAN_MAX;
			if (over < 0.01) {
				break;
			}
			for (const [name, share] of STAND_SPINE) {
				const bone = model.getObjectByName(name);
				if (bone) {
					turnBack(bone, -over * share);
				}
			}
			total += over;
		}
		if (total > 0) {
			for (const name of STAND_ARMS) {
				const bone = model.getObjectByName(name);
				if (bone) {
					turnBack(bone, total);
				}
			}
		}
	}
	if (head && headUp) {
		const lift = droop() - headTarget;
		if (Math.abs(lift) > 0.005) {
			turnBack(head, -lift);
		}
	}
	return fixes;
}

/** The scan bones of a posed robot, stood up and turned about the model's
 * upright. Null when the model has none of them. */
export function createRobotScan(
	THREE: typeof Three,
	model: Three.Object3D,
	phase: number
): RobotScan | null {
	const up = new THREE.Vector3(0, 1, 0);
	const side = new THREE.Vector3(1, 0, 0);
	model.updateMatrixWorld(true);
	const modelTurn = model.getWorldQuaternion(new THREE.Quaternion());
	const clipPose = new Map<Three.Object3D, Three.Quaternion>();
	model.traverse((bone) => {
		clipPose.set(bone, bone.quaternion.clone());
	});
	const fixes = standUp(THREE, model, modelTurn);
	// Every bone that turns or stands, with the scan's axes taken from the
	// stood-up pose so the turn stays level.
	const shares = new Map<Three.Object3D, [number, boolean]>();
	for (const [name, share, head] of SCAN_BONES) {
		const bone = model.getObjectByName(name);
		if (bone?.parent) {
			shares.set(bone, [share, head]);
		}
	}
	for (const bone of fixes.keys()) {
		if (!shares.has(bone)) {
			shares.set(bone, [0, false]);
		}
	}
	const parts: ScanPart[] = [];
	for (const [bone, [share, head]] of shares) {
		parts.push({
			axis: inParent(THREE, bone, modelTurn, up),
			base: clipPose.get(bone) ?? bone.quaternion.clone(),
			bone,
			fix: fixes.get(bone) ?? new THREE.Quaternion(),
			head,
			nod: inParent(THREE, bone, modelTurn, side),
			out: bone.quaternion.clone(),
			share,
		});
	}
	if (!parts.some((part) => part.share > 0)) {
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
				// Stand it up, nod the head, then turn it about the upright.
				part.out.copy(part.base).premultiply(part.fix);
				if (part.head && tip !== 0) {
					nod.setFromAxisAngle(part.nod, tip);
					part.out.premultiply(nod);
				}
				if (part.share > 0) {
					turn.setFromAxisAngle(
						part.axis,
						part.share * (part.head ? head : body)
					);
					part.out.premultiply(turn);
				}
				part.bone.quaternion.copy(part.out);
			}
		},
	};
}
