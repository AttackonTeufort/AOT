"use client";

import { useCallback, useLayoutEffect, useRef, useState } from "react";
import { flushSync } from "react-dom";

import { createTabSlide } from "./tab-slide";

/** Tabs slide on a phone. Wider screens change at once. */
const PHONE = "(max-width: 767.98px)";

/**
 * Tabs that slide on a phone (tab-slide.ts says what markup they need).
 *
 *   const slide = useTabSlide({ onTab, tab, tabs });
 *   bar:   <button data-tab={t} onClick={() => slide.to(t)} /> ...
 *          <span aria-hidden ref={slide.mark} />
 *   frame: <div ref={slide.frame}><div>
 *            {slide.panes.map((t) => <div data-pane={t} key={t}>...</div>)}
 *          </div></div>
 *
 * `onTab` must set `tab` at once.
 */
export function useTabSlide<T extends string>(options: {
	onTab: (tab: T) => void;
	tab: T;
	tabs: readonly T[];
}) {
	const { tab, tabs } = options;
	const [beside, setBeside] = useState<string | null>(null);
	const mark = useRef<HTMLElement | null>(null);
	const markRef = useCallback((el: HTMLElement | null) => {
		mark.current = el;
	}, []);
	const now = useRef(options);
	useLayoutEffect(() => {
		now.current = options;
	});
	const [slide] = useState(() =>
		createTabSlide({
			beside: (next) => flushSync(() => setBeside(next)),
			enabled: () => window.matchMedia(PHONE).matches,
			mark: () => mark.current,
			open: (next, old) =>
				flushSync(() => {
					setBeside(old);
					now.current.onTab(next as T);
				}),
			tab: () => now.current.tab,
			tabs: () => now.current.tabs,
		}),
	);
	const frame = useCallback(
		(el: HTMLElement | null) => (el ? slide.attach(el) : undefined),
		[slide],
	);
	// A new tab is the reason to look.
	useLayoutEffect(() => slide.show(), [slide, tab]);

	return {
		frame,
		mark: markRef,
		panes: tabs.filter((each) => each === tab || each === beside),
		to: slide.to as (tab: T) => void,
	};
}
