// Where the visitor's cursor is, for the robots to look at. One listener for
// the whole page; each stage asks for its own angle to the cursor from its
// canvas. The robots watch the cursor for as long as it is on the page, moving
// or resting, and go back to scanning on their own once it leaves. Touch has
// no hover, so on a phone they look at a finger while it is down and let go
// when it lifts or the page starts to scroll.

/** Seconds the robots take to let go once the cursor has left the page. */
const LET_GO = 1.5;

let x = 0;
let y = 0;
let onPage = false;
let leftAt = Number.NEGATIVE_INFINITY;
let listening = false;

function leave() {
	if (onPage) {
		onPage = false;
		leftAt = performance.now();
	}
}

function listen() {
	if (listening || typeof window === "undefined") {
		return;
	}
	listening = true;
	const follow = (event: PointerEvent) => {
		x = event.clientX;
		y = event.clientY;
		onPage = true;
	};
	const lift = (event: PointerEvent) => {
		if (event.pointerType === "touch") {
			leave();
		}
	};
	window.addEventListener("pointermove", follow, { passive: true });
	window.addEventListener("pointerdown", follow, { passive: true });
	window.addEventListener("pointerup", lift, { passive: true });
	window.addEventListener("pointercancel", lift, { passive: true });
	document.documentElement.addEventListener("pointerleave", leave);
	window.addEventListener("blur", leave);
}

export interface Gaze {
	/** Up (negative) or down (positive), in radians. */
	pitch: number;
	/** 0 to 1: how much the cursor leads, fading out once it leaves. */
	weight: number;
	/** Left (negative) or right (positive) of the robot, in radians. */
	yaw: number;
}

const clamp = (value: number, limit: number) =>
	Math.max(-limit, Math.min(limit, value));

/** How far the head may tip to the cursor, in radians: a glance, not a bow.
 * The robot stands above most of the page, so down is held shortest. */
const PITCH_DOWN = 0.12;
const PITCH_UP = 0.2;

/** The angle from a canvas's robot to the cursor. eyeLine is how far down
 * the canvas the robot's eyes sit, as a share of its height. */
export function gazeAt(canvas: HTMLCanvasElement, eyeLine = 0.25): Gaze {
	listen();
	const gone = (performance.now() - leftAt) / 1000;
	const weight = onPage ? 1 : Math.max(0, 1 - gone / LET_GO);
	if (weight === 0) {
		return { pitch: 0, weight, yaw: 0 };
	}
	const box = canvas.getBoundingClientRect();
	// How far the robot "stands" from the screen, so a cursor across the
	// page turns it about as far as a person would turn.
	const depth = Math.max(320, window.innerWidth * 0.32);
	const dx = x - (box.left + box.width / 2);
	const dy = y - (box.top + box.height * eyeLine);
	return {
		pitch: Math.max(-PITCH_UP, Math.min(PITCH_DOWN, Math.atan2(dy, depth))),
		weight,
		yaw: clamp(Math.atan2(dx, depth), 1.15),
	};
}

/** Eases a value toward its target, frame-rate independent. */
export function ease(from: number, to: number, delta: number, rate = 6) {
	return from + (to - from) * (1 - Math.exp(-rate * delta));
}
