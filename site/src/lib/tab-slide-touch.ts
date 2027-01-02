// Reads a finger that moves something to the side, for tab-slide.ts. It says
// nothing while the finger scrolls the page, and leaves alone what moves to
// the side by itself and the edges of the screen (the phone's Back gesture).

/** The sides of the screen belong to the phone's own Back gesture, in px. */
const EDGE = 24;
/** How far a finger moves before its direction is read, in px. */
const SLOP = 8;
/** The speed is measured over the last moves of the finger, in ms. */
const RECENT = 100;
/** A finger that stood still this long before it let go is no flick, in ms. */
const PAUSE = 80;
const SCROLLS = /auto|scroll/;
const OWN = "input, textarea, select, canvas, iframe, [contenteditable='true'], [role='slider']";

export interface DragParts {
	/** The finger goes to the side: from now on it moves the content. */
	begin: () => void;
	enabled: () => boolean;
	/** It let go at this speed (px per ms), or the phone took it away. */
	end: (speed: number, letGo: boolean) => void;
	/** How far it is from where it began. */
	move: (way: number) => void;
}

/** Whether an element scrolls to the side. */
export function scrollsSideways(el: Element) {
	return el.scrollWidth > el.clientWidth + 1 && SCROLLS.test(getComputedStyle(el).overflowX);
}

/** Whether what is under the finger moves to the side by itself. */
function movesSideways(from: Element, frame: Element) {
	for (let el: Element | null = from; el && el !== frame; el = el.parentElement) {
		if (el.matches(OWN) || getComputedStyle(el).touchAction === "none" || scrollsSideways(el)) {
			return true;
		}
	}
	return false;
}

/** Watches the fingers on `frame`; returns what stops it. */
export function watchDrag(frame: HTMLElement, parts: DragParts) {
	let stop = new AbortController();

	function onTouchStart(event: TouchEvent) {
		const [touch] = event.touches;
		const target = event.target as HTMLElement;
		if (
			!(touch && parts.enabled()) ||
			event.touches.length > 1 ||
			touch.clientX <= EDGE ||
			touch.clientX >= innerWidth - EDGE ||
			movesSideways(target, frame)
		) {
			return;
		}
		const { clientX: x, clientY: y, identifier } = touch;
		let start = x;
		let moving = false;
		let recent = [{ at: event.timeStamp, x }];
		stop.abort();
		const own = new AbortController();
		stop = own;
		const ours = (e: TouchEvent) => [...e.touches].find((each) => each.identifier === identifier);

		const move = (e: TouchEvent) => {
			const finger = ours(e);
			if (!finger) {
				return;
			}
			if (!moving) {
				const across = Math.abs(finger.clientX - x);
				const down = Math.abs(finger.clientY - y);
				if (e.touches.length === 1 && Math.max(across, down) < SLOP) {
					return;
				}
				if (e.touches.length > 1 || down > across) {
					own.abort();
					return;
				}
				moving = true;
				start = finger.clientX;
				parts.begin();
			}
			recent = [
				...recent.filter(({ at }) => e.timeStamp - at < RECENT),
				{ at: e.timeStamp, x: finger.clientX },
			];
			parts.move(finger.clientX - start);
		};

		const end = (e: TouchEvent, letGo: boolean) => {
			// Another finger that lets go ends nothing.
			if (letGo && ours(e)) {
				return;
			}
			own.abort();
			if (!moving) {
				return;
			}
			const first = recent[0];
			const last = recent[recent.length - 1];
			const rested = e.timeStamp - last.at > PAUSE;
			parts.end(rested ? 0 : (last.x - first.x) / Math.max(1, last.at - first.at), letGo);
		};

		// On the touched element: it still gets its events when it is replaced.
		const quiet = { passive: true, signal: own.signal };
		target.addEventListener("touchmove", move, quiet);
		target.addEventListener("touchend", (e) => end(e, true), quiet);
		target.addEventListener("touchcancel", (e) => end(e, false), quiet);
	}

	frame.addEventListener("touchstart", onTouchStart, { passive: true });
	return () => {
		stop.abort();
		frame.removeEventListener("touchstart", onTouchStart);
	};
}
