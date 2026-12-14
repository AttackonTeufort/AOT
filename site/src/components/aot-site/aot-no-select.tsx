"use client";

import { useEffect } from "react";

// Select all (Ctrl+A, Cmd+A) on the Attack on Teufort page. CSS keeps the
// page itself from being selected (base-and-hero.css), but the browser's
// select all would still take every block marked data-copyable (the kit's
// commands and snippets). So: in a form field it works as always; in a
// copyable block (focused, or holding the selection) it selects that block
// alone, like a code box; anywhere else it selects nothing. Screen readers
// read the page their own way and are not affected.

/** The block marked copyable that an element sits in, if any. */
function copyableOf(node: Node | null | undefined): Element | null {
	const element = node instanceof Element ? node : (node?.parentElement ?? null);
	return element?.closest("[data-copyable]") ?? null;
}

export function AotNoSelect() {
	useEffect(() => {
		const onKeyDown = (event: KeyboardEvent) => {
			if (
				event.key.toLowerCase() !== "a" ||
				!(event.ctrlKey || event.metaKey) ||
				event.altKey ||
				event.shiftKey
			) {
				return;
			}
			const target = event.target instanceof Element ? event.target : null;
			if (target?.closest("input, textarea, select, [contenteditable='true']")) {
				return;
			}
			event.preventDefault();
			const selection = window.getSelection();
			const block = copyableOf(target) ?? copyableOf(selection?.anchorNode);
			if (block) {
				selection?.selectAllChildren(block);
			} else {
				selection?.removeAllRanges();
			}
		};
		document.addEventListener("keydown", onKeyDown);
		return () => document.removeEventListener("keydown", onKeyDown);
	}, []);

	return null;
}
