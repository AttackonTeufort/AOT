// Tabs that slide on a phone. The content and the mark on the active tab
// follow the finger, and a tap slides the same way. Places are measured, so
// tabs may have any width and their bar may scroll to the side. At rest
// nothing is left on the page: no transform, no clip, no second pane.
//
// Markup:
//   bar    position: relative. Holds the tabs, each with data-tab="<tab>",
//          and the mark as a direct child (position: absolute). While things
//          move the bar has data-sliding: show the mark then, and take the
//          active tab's own background away. The tabs' text goes from one
//          colour to the other by itself.
//   frame  Given to attach(). On phones: touch-action: pan-y pinch-zoom, and
//          negative side margins with equal padding, so a pane leaves at the
//          edge of the screen or card. scroll-margin-top: what stays on screen
//          above the content after a change from a scrolled page.
//   track  The frame's only child.
//   panes  Children of the track with data-pane="<tab>". Only the open one is
//          on the page, and while it moves the one beside it.

import { prefersReducedMotion } from "./reduced-motion";
import { scrollsSideways, watchDrag } from "./tab-slide-touch";

const MS = 320;
const EASE = "cubic-bezier(0.32, 0.72, 0, 1)";
/** From this speed a finger that lets go turns the page, in px per ms. */
const FLICK = 0.3;
/** At the first and last tab the content moves this much less. */
const GIVE = 4;
const SCROLLS = /auto|scroll/;

interface Place {
	left: number;
	width: number;
}

/** What the bar shows: where the mark is, and how active each tab looks (0 to 1). */
interface Look {
	lit: Map<string, number>;
	mark: Place | null;
}

export interface TabSlideParts {
	/** Puts this tab's pane on the page beside the open one; null takes it off. */
	beside: (tab: string | null) => void;
	/** False from tablet width up: a tab then opens at once. */
	enabled: () => boolean;
	mark: () => HTMLElement | null;
	/** Opens `next` and keeps the pane of `old`, both before it returns. */
	open: (next: string, old: string | null) => void;
	tab: () => string;
	tabs: () => readonly string[];
}

const mix = (from: number, to: number, share: number) => from + (to - from) * share;
const px = (value: number) => `${value}px`;

export function createTabSlide(parts: TabSlideParts) {
	let frame: HTMLElement | null = null;
	let running: Animation[] = [];
	let lifted = false;
	/** The pane beside the open one while a finger moves it. */
	let next: string | null = null;
	/** The text colour of an active and of any other tab. */
	let ink: { off: string; on: string } | null = null;

	const track = () => frame?.firstElementChild as HTMLElement;
	const width = () => frame?.clientWidth || 1;
	const shareOf = (x: number) => Math.min(1, Math.abs(x) / width());
	const bar = () => parts.mark()?.parentElement ?? null;
	const button = (tab: string) =>
		bar()?.querySelector<HTMLElement>(`[data-tab="${CSS.escape(tab)}"]`) ?? null;
	const pane = (tab: string) =>
		[...track().children].find(
			(el): el is HTMLElement => (el as HTMLElement).dataset.pane === tab,
		);

	/** Where a tab is inside its bar. */
	function placeOf(tab: string | undefined): Place | null {
		const row = bar();
		const el = tab === undefined ? null : button(tab);
		if (!(row && el)) {
			return null;
		}
		const at = el.getBoundingClientRect();
		const left = at.left - row.getBoundingClientRect().left - row.clientLeft + row.scrollLeft;
		return { left, width: at.width };
	}

	/** The tab on the side the content is moved away from. */
	function toward(x: number): string | undefined {
		const tabs = parts.tabs();
		return x ? tabs[tabs.indexOf(parts.tab()) - Math.sign(x)] : undefined;
	}

	/** How the bar looks while the content is moved by `x`. */
	function lookAt(x: number): Look {
		const share = shareOf(x);
		const side = toward(x);
		const lit = new Map<string, number>([[parts.tab(), side === undefined ? 1 : 1 - share]]);
		if (side !== undefined) {
			lit.set(side, share);
		}
		const here = placeOf(parts.tab());
		const there = placeOf(side);
		if (here && there) {
			const left = mix(here.left, there.left, share);
			return { lit, mark: { left, width: mix(here.width, there.width, share) } };
		}
		if (!(here && x)) {
			return { lit, mark: here };
		}
		// Nothing on that side: the mark is pressed against the end of the bar.
		const less = here.width * share;
		return { lit, mark: { left: here.left + (x < 0 ? less : 0), width: here.width - less } };
	}

	const inkAt = (share: number) =>
		ink ? `color-mix(in srgb, ${ink.on} ${share * 100}%, ${ink.off})` : "";

	function wear({ lit, mark: at }: Look) {
		const mark = parts.mark();
		if (mark && at) {
			mark.style.transition = "none";
			mark.style.left = px(at.left);
			mark.style.width = px(at.width);
		}
		for (const tab of parts.tabs()) {
			button(tab)?.style.setProperty("color", inkAt(lit.get(tab) ?? 0));
		}
	}

	function undress() {
		for (const name of ["left", "width", "transition"]) {
			parts.mark()?.style.removeProperty(name);
		}
		for (const tab of parts.tabs()) {
			button(tab)?.style.removeProperty("color");
		}
	}

	/** What scrolls the bar to the side, and how far so `place` is in its middle. */
	function inView(place: Place | null) {
		const row = bar();
		let box: Element | null = row;
		while (box && !scrollsSideways(box)) {
			box = box.parentElement;
		}
		if (!(row && box && place)) {
			return null;
		}
		const inset =
			box === row
				? 0
				: row.getBoundingClientRect().left - box.getBoundingClientRect().left + box.scrollLeft;
		const left = inset + place.left + (place.width - box.clientWidth) / 2;
		return { box, left: Math.max(0, Math.min(box.scrollWidth - box.clientWidth, left)) };
	}

	/** What scrolls the page, and how far it is when the content starts on top. */
	function onTop() {
		const root = document.scrollingElement ?? document.documentElement;
		let box = frame?.parentElement ?? root;
		while (
			box !== root &&
			box.parentElement &&
			!(box.scrollHeight > box.clientHeight + 1 && SCROLLS.test(getComputedStyle(box).overflowY))
		) {
			box = box.parentElement;
		}
		if (!frame) {
			return { box: root, top: 0 };
		}
		const above = Number.parseFloat(getComputedStyle(frame).scrollMarginTop) || 0;
		const edge = box === root ? 0 : box.getBoundingClientRect().top;
		const top = frame.getBoundingClientRect().top - edge + box.scrollTop - above;
		return { box, top: Math.max(0, top) };
	}

	function park(tab: string, x: number, top: number) {
		const el = pane(tab);
		if (el) {
			el.inert = true;
			Object.assign(el.style, { left: px(x), position: "absolute", top: px(top), width: "100%" });
		}
	}

	function unpark(el: HTMLElement) {
		el.inert = false;
		for (const name of ["position", "left", "top", "width"]) {
			el.style.removeProperty(name);
		}
	}

	function lift() {
		const row = bar();
		if (!lifted && row) {
			const other = parts.tabs().find((tab) => tab !== parts.tab());
			const on = button(parts.tab());
			const off = other === undefined ? null : button(other);
			ink = on && off ? { off: getComputedStyle(off).color, on: getComputedStyle(on).color } : null;
			row.dataset.sliding = "";
		}
		lifted = true;
		if (frame) {
			frame.style.overflow = "clip";
			track().style.position = "relative";
		}
	}

	/** Ends a slide at once and leaves the page as it was before. */
	function tidy() {
		const old = running;
		running = [];
		lifted = false;
		next = null;
		for (const animation of old) {
			animation.cancel();
		}
		undress();
		delete bar()?.dataset.sliding;
		if (!frame) {
			return;
		}
		frame.style.removeProperty("overflow");
		frame.style.removeProperty("height");
		const content = track();
		content.style.removeProperty("position");
		content.style.removeProperty("transform");
		for (const el of content.children) {
			unpark(el as HTMLElement);
		}
		parts.beside(null);
	}

	/** Slides from where the content, the bar and the height are to rest. */
	function settle(x: number, from: Look, height: number) {
		if (!frame) {
			return;
		}
		const timing = { duration: MS, easing: EASE };
		const { box } = onTop();
		const scroll = box.scrollTop;
		track().style.removeProperty("transform");
		frame.style.removeProperty("height");
		undress();
		const end = frame.offsetHeight;
		const to = placeOf(parts.tab());
		const main = track().animate(
			[{ transform: `translateX(${px(x)})` }, { transform: "translateX(0)" }],
			timing,
		);
		running = [main];
		const mark = parts.mark();
		if (mark && from.mark && to) {
			const places = [from.mark, to].map((at) => ({ left: px(at.left), width: px(at.width) }));
			running.push(mark.animate(places, timing));
		}
		for (const tab of ink ? parts.tabs() : []) {
			const was = from.lit.get(tab) ?? 0;
			const now = tab === parts.tab() ? 1 : 0;
			const el = was === now ? null : button(tab);
			if (el) {
				running.push(el.animate([{ color: inkAt(was) }, { color: inkAt(now) }], timing));
			}
		}
		if (Math.abs(end - height) > 1) {
			running.push(frame.animate([{ height: px(height) }, { height: px(end) }], timing));
		}
		// Measured without its height the page was shorter for a moment, which can
		// move it up. It is long again now.
		box.scrollTo({ behavior: "instant", top: scroll });
		const view = inView(to);
		view?.box.scrollTo({ behavior: "smooth", left: view.left });
		main.onfinish = () => {
			if (running[0] === main) {
				tidy();
			}
		};
	}

	/** Opens `tab`. `x` is how far a finger has already moved the content. */
	function to(tab: string, x = 0) {
		const old = parts.tab();
		const tabs = parts.tabs();
		const step = Math.sign(tabs.indexOf(tab) - tabs.indexOf(old));
		if (!step) {
			return;
		}
		if (!(frame && parts.enabled())) {
			parts.open(tab, null);
			return;
		}
		if (prefersReducedMotion()) {
			parts.open(tab, null);
			const { box, top } = onTop();
			box.scrollTo({ behavior: "instant", top: Math.min(box.scrollTop, top) });
			return;
		}
		if (!x) {
			tidy();
		}
		const from = lookAt(x);
		const height = frame.offsetHeight;
		const was = frame.getBoundingClientRect().top;
		const { box, top } = onTop();
		const scroll = Math.min(box.scrollTop, top);
		lift();
		// Keeps the page as long as it is while one pane takes the other's place.
		frame.style.height = px(height);
		parts.open(tab, old);
		if (parts.tab() !== tab) {
			// Turned down, such as by a question about unsaved changes.
			settle(x, from, height);
			return;
		}
		next = null;
		// The new pane starts on top. The old one keeps its place on the screen.
		box.scrollTo({ behavior: "instant", top: scroll });
		const opened = pane(tab);
		if (opened) {
			unpark(opened);
		}
		park(old, -step * width(), was - frame.getBoundingClientRect().top);
		settle(step * width() + x, from, height);
	}

	/** What a finger does with the content, from its first move to the side. */
	function drag() {
		let moved = 0;
		let base = 0;
		/** The frame's own padding, which a pane's height does not have. */
		let pad = 0;
		let scrolled: number | null = null;
		return {
			begin() {
				moved = 0;
				scrolled = null;
				if (!prefersReducedMotion()) {
					tidy();
					base = frame?.offsetHeight ?? 0;
					pad = base - (track()?.offsetHeight ?? 0);
					lift();
				}
			},
			enabled: () => parts.enabled(),
			end(speed: number, letGo: boolean) {
				const way = Math.sign(moved);
				const goal = toward(moved);
				const turns =
					Math.abs(speed) > FLICK
						? Math.sign(speed) === way
						: Math.abs(moved) > width() / 2;
				if (letGo && goal !== undefined && turns) {
					to(goal, prefersReducedMotion() ? 0 : moved);
				} else if (frame && !prefersReducedMotion()) {
					settle(moved, lookAt(moved), frame.offsetHeight);
				}
			},
			move(way: number) {
				if (!frame || prefersReducedMotion()) {
					moved = way;
					return;
				}
				const side = way ? (toward(way) ?? null) : next;
				if (side !== next) {
					next = side;
					parts.beside(side);
				}
				// At the first and the last tab it gives way a little.
				moved = side ? way : way / GIVE;
				const share = shareOf(moved);
				if (side && way) {
					const { box, top } = onTop();
					park(side, -Math.sign(way) * width(), Math.max(0, box.scrollTop - top));
				}
				track().style.transform = `translateX(${px(moved)})`;
				// A longer pane makes room for itself on the way in.
				const other = side ? pane(side) : undefined;
				const needs = other ? other.offsetTop + other.offsetHeight + pad : 0;
				frame.style.height = px(Math.max(base, mix(base, needs, share)));
				wear(lookAt(moved));
				const view = inView(placeOf(side ?? undefined));
				if (view) {
					scrolled ??= view.box.scrollLeft;
					const left = mix(scrolled, view.left, share);
					view.box.scrollTo({ behavior: "instant", left });
				}
			},
		};
	}

	return {
		/** Gives the slide its frame; returns what takes it away again. */
		attach(el: HTMLElement) {
			frame = el;
			const unwatch = watchDrag(el, drag());
			return () => {
				unwatch();
				for (const animation of running) {
					animation.onfinish = null;
					animation.cancel();
				}
				running = [];
				lifted = false;
				next = null;
				frame = null;
			};
		},
		/** Scrolls the bar so the active tab is on it, such as after a reload. */
		show() {
			if (!lifted && parts.enabled()) {
				const view = inView(placeOf(parts.tab()));
				view?.box.scrollTo({ behavior: "instant", left: view.left });
			}
		},
		to: (tab: string) => to(tab),
	};
}
