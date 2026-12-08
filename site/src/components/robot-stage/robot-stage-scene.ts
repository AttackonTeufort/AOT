// A robot's three.js scene: the game's own model on a turntable, playing its
// idle with a slow scan on top (robot-stage-scan) that gives way to watching
// the cursor while it moves (robot-stage-gaze), in a neutral studio light
// (robot-stage-look), turned by drag and click (robot-stage-turn). The Tank
// has no clip, so its engine idles instead. It draws only while on screen.

import type * as Three from "three";

import {
	createMercRenderer,
	freeMeshes,
	idleClip,
	loadMercKit,
} from "./robot-stage-kit";
import { ease, gazeAt } from "./robot-stage-gaze";
import { lightStage, shadeModel } from "./robot-stage-look";
import { createRobotScan, type RobotScan } from "./robot-stage-scan";
import { createTurnControl } from "./robot-stage-turn";

/** Where the camera rests: a three-quarter view, like the game's loadout. */
const REST_YAW = -0.42;

export type Stage = {
	dispose: () => void;
	spin: () => void;
};

export interface StageOptions {
	modelUrl: string;
	onFail: () => void;
	onReady: () => void;
	reducedMotion: boolean;
}

/** Bounds of the model's pose right now. Skinned meshes cache theirs, so
 * recompute it from the bones each time. */
function posedBox(THREE: typeof Three, model: Three.Object3D): Three.Box3 {
	model.updateMatrixWorld(true);
	model.traverse((child) => {
		const skinned = child as Three.SkinnedMesh;
		if (skinned.isSkinnedMesh) {
			skinned.computeBoundingBox();
		}
	});
	return new THREE.Box3().setFromObject(model);
}

export async function createStage(
	canvas: HTMLCanvasElement,
	{ modelUrl, onFail, onReady, reducedMotion }: StageOptions
): Promise<Stage> {
	const { GLTFLoader, MeshoptDecoder, THREE } = await loadMercKit();

	const renderer = createMercRenderer(THREE, canvas, 1.15);
	const scene = new THREE.Scene();
	const camera = new THREE.PerspectiveCamera(24, 1, 0.1, 200);
	await lightStage(THREE, renderer, scene, true);

	const turntable = new THREE.Group();
	scene.add(turntable);

	let mixer: Three.AnimationMixer | null = null;
	/** Where the model rests, for the Tank's engine rumble. */
	let restY = 0;
	let height = 0;
	let idleModel: Three.Object3D | null = null;
	let scan: RobotScan | null = null;
	const scanPhase = Math.random() * Math.PI * 2;
	let disposed = false;
	/** The model's bounds, once it is in: height, and the widest it gets
	 * while it turns. */
	let framed: { height: number; width: number } | null = null;
	/** How far down the canvas the robot's eyes sit, as a share of it. */
	let eyeLine = 0.25;

	// Fit the model by its height and by its turning width, so a wide robot
	// or the Tank stays inside a narrow stage, feet near the foot of the view.
	function frame() {
		if (!framed) {
			return;
		}
		const { height: tall, width } = framed;
		const half = (camera.fov * Math.PI) / 360;
		const halfWide = Math.atan(Math.tan(half) * camera.aspect);
		const distance = Math.max(
			(tall * 0.62) / Math.tan(half),
			(width * 0.5) / Math.tan(halfWide) + width * 0.3
		);
		const reach = distance * Math.tan(half);
		const aim = Math.max(tall * 0.5, reach * 0.8);
		// Level with the aim: a camera looking down tips a tall robot's
		// shoulders toward the viewer and reads as a stoop.
		camera.position.set(0, aim, distance);
		camera.lookAt(0, aim, 0);
		// Where the head sits on the canvas, for the cursor's angle to it.
		const head = idleModel?.getObjectByName("bip_head");
		if (head) {
			camera.updateMatrixWorld();
			const at = head.getWorldPosition(new THREE.Vector3()).project(camera);
			eyeLine = Math.min(0.9, Math.max(0.05, (1 - at.y) / 2));
		}
	}

	const loader = new GLTFLoader();
	loader.setMeshoptDecoder(MeshoptDecoder);
	loader.load(
		modelUrl,
		(gltf) => {
			if (disposed) {
				return;
			}
			const model = gltf.scene;
			shadeModel(THREE, model, false, true);
			turntable.add(model);
			idleModel = model;
			const clip = idleClip(gltf.animations);
			let action: Three.AnimationAction | null = null;
			if (clip) {
				mixer = new THREE.AnimationMixer(model);
				action = mixer.clipAction(clip).play();
				mixer.setTime(0);
				// A robot plays TF2's own combat stand for its weapon. That
				// loop only breathes, so the stage adds a slow scan on top.
				scan = createRobotScan(THREE, model, scanPhase);
			}
			// Bounds in the loop's first frame, before the random start below.
			const box = posedBox(THREE, model);
			if (mixer && action && clip) {
				// Start each model somewhere in its loop, so a page of robots
				// does not breathe in step.
				action.time = reducedMotion ? 0 : Math.random() * clip.duration;
				mixer.update(0);
			}
			// Frame from the posed bounds, feet on the plinth.
			const center = box.getCenter(new THREE.Vector3());
			const size = box.getSize(new THREE.Vector3());
			model.position.sub(new THREE.Vector3(center.x, box.min.y, center.z));
			restY = model.position.y;
			height = size.y;
			framed = { height, width: Math.hypot(size.x, size.z) };
			resize();
			onReady();
		},
		undefined,
		() => {
			if (!disposed) {
				onFail();
			}
		}
	);

	const turn = createTurnControl(canvas, REST_YAW, reducedMotion);

	function resize() {
		const { clientWidth, clientHeight } = canvas;
		if (!(clientWidth && clientHeight)) {
			return;
		}
		renderer.setSize(clientWidth, clientHeight, false);
		camera.aspect = clientWidth / clientHeight;
		camera.updateProjectionMatrix();
		frame();
	}
	const resizeObserver = new ResizeObserver(resize);
	resizeObserver.observe(canvas);

	let visible = true;
	// A slow frame can hand over several entries at once: the newest counts.
	const intersection = new IntersectionObserver((entries) => {
		visible = Boolean(entries.at(-1)?.isIntersecting);
	});
	intersection.observe(canvas);

	const clock = new THREE.Clock();
	/** The cursor's pull, eased: the turntable takes half the turn, the
	 * torso and head the other half (robot-stage-scan). */
	const look = { pitch: 0, weight: 0, yaw: 0 };
	renderer.setAnimationLoop(() => {
		const delta = Math.min(clock.getDelta(), 0.1);
		if (!visible || document.hidden) {
			return;
		}
		if (!reducedMotion) {
			const gaze = gazeAt(canvas, eyeLine);
			look.weight = ease(look.weight, gaze.weight, delta, 3);
			look.yaw = ease(look.yaw, gaze.yaw, delta, 5);
			look.pitch = ease(look.pitch, gaze.pitch, delta, 5);
		}
		// Without bones to turn (the Tank), the whole robot turns to watch.
		const bodyShare = scan ? 0.5 : 0.8;
		turntable.rotation.y =
			turn.step(delta) + look.yaw * bodyShare * look.weight;
		if (mixer && !reducedMotion) {
			mixer.update(delta);
			scan?.update(clock.elapsedTime, {
				pitch: look.pitch,
				weight: look.weight,
				yaw: look.yaw * (1 - bodyShare),
			});
		} else if (idleModel && !mixer && !reducedMotion) {
			// No clip (the Tank): its engine idles, a fast shudder on a slow
			// rock, so it never sits dead still on the plinth.
			const now = clock.elapsedTime;
			idleModel.position.y =
				restY +
				height * (0.0035 * Math.sin(now * 41) + 0.002 * Math.sin(now * 2.3));
			idleModel.rotation.z = 0.004 * Math.sin(now * 1.7);
		}
		renderer.render(scene, camera);
	});

	return {
		dispose() {
			disposed = true;
			renderer.setAnimationLoop(null);
			resizeObserver.disconnect();
			intersection.disconnect();
			turn.dispose();
			freeMeshes(THREE, scene);
			scene.environment?.dispose();
			renderer.dispose();
		},
		spin: turn.spin,
	};
}
