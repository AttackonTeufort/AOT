// A click or tap beside the picture closes the viewer (titantf/titan#1518).
// ramka closes only on a press on its Content itself, and the slides cover all
// of that, so the viewers of the landing page (site/) and the docs (docs/) put
// these handlers on their Content. They are capture handlers: a zoomed-in
// picture stops its own pointer events from bubbling. No react here: web/ has
// no packages of its own.

/** How far a press may move and still be a click, in px (ramka's tap too). */
const SLOP = 10;

/**
 * Drawn over the slides. The bottom row's text, and an arrow at the end of the
 * row, let a press through to the slide behind them.
 */
const OVERLAYS =
	"[data-ramka-caption], [data-ramka-counter], [data-ramka-previous], [data-ramka-next]";

/** On the viewer while the picture is pulled, and as it settles or leaves. */
const PULL_MARKS = [
	"data-pulling",
	"data-pull-dismissing",
	"data-pull-snapping",
] as const;

/** The parts of a pointer event that decide; `currentTarget` is the viewer. */
export interface ViewerPointer {
	button: number;
	clientX: number;
	clientY: number;
	currentTarget: Element;
	isPrimary: boolean;
	target: EventTarget;
}

/** A press that began beside the picture and is still a click: its start. */
export interface OutsidePress {
	x: number;
	y: number;
}

/**
 * Nothing to see yet (still loading, or it failed) and no known size: the
 * picture's box is then the whole slide, all of it empty. A video's box never
 * counts as empty: ramka puts its poster in there as a picture of its own.
 */
function isBlank(media: Element): boolean {
	const drawn =
		media.hasAttribute("data-width") || media.hasAttribute("data-placeholder");
	return !drawn && media.querySelector<HTMLImageElement>("img:not([data-ramka-media-poster])")?.naturalWidth === 0;
}

/** Is this point of the viewer empty: no picture, video, control or text there? */
function isOutside(event: ViewerPointer): boolean {
	const target = event.target as Element;
	if (!target.closest("[data-ramka-slides]")) {
		return false;
	}
	const media = target.closest("[data-ramka-media]");
	if (media && !isBlank(media)) {
		return false;
	}
	const overlays = Array.from(event.currentTarget.querySelectorAll(OVERLAYS));
	return !overlays.some((overlay) => {
		const box = overlay.getBoundingClientRect();
		return (
			event.clientX >= box.left &&
			event.clientX < box.right &&
			event.clientY >= box.top &&
			event.clientY < box.bottom
		);
	});
}

/** A pointer went down: the press that may close. A second finger ends it. */
export function startPress(event: ViewerPointer): OutsidePress | null {
	return event.isPrimary && event.button === 0 && isOutside(event)
		? { x: event.clientX, y: event.clientY }
		: null;
}

/** The pointer moved or went up: null once it is a drag, a swipe or a pull. */
export function keepPress(
	press: OutsidePress | null,
	event: ViewerPointer
): OutsidePress | null {
	if (!press) {
		return null;
	}
	const moved = Math.hypot(event.clientX - press.x, event.clientY - press.y);
	const pulled = PULL_MARKS.some((mark) =>
		event.currentTarget.hasAttribute(mark)
	);
	return moved > SLOP || pulled ? null : press;
}

/**
 * Does the click after `press` close the viewer? `detail` is the click's
 * count: 2 is the second half of a double click (on the thumbnail that opened
 * the viewer, say), 0 is a key on a button.
 */
export const closesViewer = (
	press: OutsidePress | null,
	detail: number
): boolean => press !== null && detail === 1;

/** The part of ramka's handle (Lightbox.createHandle) that closes its viewer. */
interface ClosableViewer {
	close: () => void;
	readonly isOpen: boolean;
}

/** The handlers for `Lightbox.Content` that close `viewer`; make them once. */
export function closeOnOutsideClick(viewer: ClosableViewer) {
	let press: OutsidePress | null = null;
	const keep = (event: ViewerPointer) => {
		press = keepPress(press, event);
	};
	return {
		onClick: (event: { detail: number }) => {
			const closes = closesViewer(press, event.detail);
			press = null;
			if (closes && viewer.isOpen) {
				viewer.close();
			}
		},
		onPointerCancelCapture: () => {
			press = null;
		},
		onPointerDownCapture: (event: ViewerPointer) => {
			press = startPress(event);
		},
		onPointerMoveCapture: keep,
		onPointerUpCapture: keep,
	};
}
