// Keeps an open page of aot.titan.tf on the deployed build, for the landing
// page (site/) and the docs (docs/) alike: both put freshBuildScript() at the
// top of their pages as one inline script, which runs before any of their own
// code.
//
// - Each web build has an id (tools/web.ts, AOT_BUILD_ID), written into the
//   pages and into /version.json at the root of the host.
// - A new deploy: the page asks /version.json when it is shown again, gets
//   the focus, or every few minutes. When the answer differs, it loads again
//   quietly: at once when the tab is not shown, on the next click of a link of
//   the site (a full load instead of an in-place one), or after a long time
//   with no input. Never while a text field (the docs search) has the focus.
// - Code of a build that is gone (a chunk that fails to load): the page loads
//   again at once, since it is broken anyway.
// Each reload is done once per reason and build in a tab (sessionStorage), so
// a wrong answer or a file that stays missing never makes the page loop.
//
// Every function here uses nothing outside its own body and its arguments:
// freshBuildScript sends their text to the page.

/** The id of a build made outside tools/web.ts (next dev, a bare next build). */
export const DEV_BUILD = "dev";

/** The part of sessionStorage the reload marks use. */
export type ReloadMarks = Pick<Storage, "getItem" | "setItem">;

/** Why the page loads again: a new deploy (its build), or code that is gone. */
export type ReloadKind = "deploy" | "stale-code";

/**
 * Marks a reload as done and answers true, or answers false when it was done
 * before in this tab for the same reason and build. Storage that cannot be
 * written (private mode on some browsers) answers false too.
 */
export function claimReload(marks: ReloadMarks, kind: ReloadKind, build: string): boolean {
	const key = `aot-reload:${kind}:${build}`;
	try {
		if (marks.getItem(key) !== null) {
			return false;
		}
		marks.setItem(key, String(Date.now()));
		return marks.getItem(key) !== null;
	} catch {
		return false;
	}
}

/**
 * Whether an error (or a rejection's reason, or an error's message) is code of
 * a build that is gone: what Next and the browsers say when a chunk of code or
 * styles could not be loaded.
 */
export function isStaleCodeError(error: unknown): boolean {
	const staleCode =
		// biome-ignore lint/performance/useTopLevelRegex: the inline script runs this function's text alone
		/ChunkLoadError|Loading (?:CSS )?chunk [\w./-]+ failed|Failed to fetch dynamically imported module|error loading dynamically imported module|Importing a module script failed|Unable to preload CSS/i;
	if (typeof error === "string") {
		return staleCode.test(error);
	}
	if (typeof error !== "object" || error === null) {
		return false;
	}
	const { message, name } = error as { message?: unknown; name?: unknown };
	return name === "ChunkLoadError" || (typeof message === "string" && staleCode.test(message));
}

/** Whether a file that failed to load is built code of the landing or the docs. */
export function isBuiltCodeUrl(url: string, origin: string): boolean {
	try {
		const parsed = new URL(url, origin);
		return parsed.origin === origin && /^\/(?:docs\/)?_next\/static\//.test(parsed.pathname);
	} catch {
		return false;
	}
}

/** The deployed build in an answer of /version.json, or null. */
export function deployedBuild(answer: unknown): string | null {
	if (typeof answer !== "object" || answer === null) {
		return null;
	}
	const { build } = answer as { build?: unknown };
	return typeof build === "string" && build.length > 0 && build.length < 200 ? build : null;
}

/** Elements that take typing: a reload waits while one has the focus. */
export function isEditable(element: { isContentEditable?: boolean; tagName?: string } | null): boolean {
	if (!element) {
		return false;
	}
	const tag = typeof element.tagName === "string" ? element.tagName.toUpperCase() : "";
	return element.isContentEditable === true || tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT";
}

/** The page as freshBuild uses it: window and document in the browser. */
export interface FreshWindow {
	addEventListener: (type: string, listener: (event: never) => void, capture?: boolean) => void;
	document: {
		activeElement: { isContentEditable?: boolean; tagName?: string } | null;
		addEventListener: (type: string, listener: () => void) => void;
		visibilityState: string;
	};
	fetch: (url: string, init: { cache: "no-store" }) => Promise<{ json: () => Promise<unknown>; ok: boolean }>;
	location: { assign: (url: string) => void; origin: string; reload: () => void };
	readonly sessionStorage: ReloadMarks;
	setInterval: (callback: () => void, ms: number) => unknown;
}

/** The helpers freshBuild takes as arguments, so the inline script carries them. */
export interface FreshHelpers {
	claim: typeof claimReload;
	deployed: typeof deployedBuild;
	editable: typeof isEditable;
	isBuilt: typeof isBuiltCodeUrl;
	isStale: typeof isStaleCodeError;
}

/** When freshBuild asks and reloads, in milliseconds. */
export interface FreshTiming {
	/** Ask /version.json at most this often while the tab is shown. */
	check: number;
	/** A waiting reload happens on a shown tab after this long with no input. */
	idle: number;
	/** How often a waiting reload looks for its moment. */
	tick: number;
}

export const TIMING: FreshTiming = { check: 5 * 60 * 1000, idle: 15 * 60 * 1000, tick: 30 * 1000 };

/** Starts both guards for a build. Does nothing for a dev build. */
export function freshBuild(
	win: FreshWindow,
	build: string,
	helpers: FreshHelpers,
	timing: FreshTiming,
	now: () => number
): void {
	if (build === "dev") {
		return;
	}
	const doc = win.document;
	const marks = (): ReloadMarks | null => {
		try {
			return win.sessionStorage;
		} catch {
			return null;
		}
	};
	const reloadOnce = (kind: ReloadKind, id: string): boolean => {
		const store = marks();
		if (store && helpers.claim(store, kind, id)) {
			win.location.reload();
			return true;
		}
		return false;
	};

	// Code that is gone. Capture: a script or style that fails to load does not bubble.
	const staleCode = () => reloadOnce("stale-code", build);
	win.addEventListener(
		"error",
		((event: { error?: unknown; message?: unknown; target?: { href?: unknown; src?: unknown; tagName?: unknown } | null }) => {
			const target = event.target;
			const tag = target && typeof target.tagName === "string" ? target.tagName.toUpperCase() : "";
			const file = tag === "SCRIPT" ? target?.src : tag === "LINK" ? target?.href : null;
			if (
				(typeof file === "string" && helpers.isBuilt(file, win.location.origin)) ||
				helpers.isStale(event.error) ||
				helpers.isStale(event.message)
			) {
				staleCode();
			}
		}) as (event: never) => void,
		true
	);
	win.addEventListener("unhandledrejection", ((event: { reason?: unknown }) => {
		if (helpers.isStale(event.reason)) {
			staleCode();
		}
	}) as (event: never) => void);

	// A new deploy.
	let waiting: string | null = null;
	let lastCheck = 0;
	let lastInput = now();
	const hidden = () => doc.visibilityState === "hidden";
	const settle = () => {
		if (waiting === null || helpers.editable(doc.activeElement)) {
			return;
		}
		if (hidden() || now() - lastInput >= timing.idle) {
			reloadOnce("deploy", waiting);
		}
	};
	const check = () => {
		if (now() - lastCheck < 10_000) {
			settle();
			return;
		}
		lastCheck = now();
		win.fetch("/version.json", { cache: "no-store" })
			.then((response) => (response.ok ? response.json() : null))
			.then((answer) => {
				const next = helpers.deployed(answer);
				if (next !== null && next !== build) {
					waiting = next;
					settle();
				}
			})
			.catch(() => undefined);
	};

	for (const type of ["keydown", "pointerdown", "wheel", "touchstart"]) {
		win.addEventListener(type, () => {
			lastInput = now();
		}, true);
	}
	win.addEventListener("focus", check);
	doc.addEventListener("visibilitychange", () => (hidden() ? settle() : check()));
	// The next link of the site loads in full, on the new build, instead of in place.
	win.addEventListener(
		"click",
		((event: {
			altKey?: boolean;
			button?: number;
			ctrlKey?: boolean;
			defaultPrevented?: boolean;
			metaKey?: boolean;
			preventDefault: () => void;
			shiftKey?: boolean;
			stopImmediatePropagation: () => void;
			target?: { closest?: (selector: string) => { getAttribute: (name: string) => string | null; href?: string } | null } | null;
		}) => {
			if (waiting === null || event.defaultPrevented || event.button !== 0) {
				return;
			}
			if (event.altKey || event.ctrlKey || event.metaKey || event.shiftKey) {
				return;
			}
			const link = event.target && typeof event.target.closest === "function" ? event.target.closest("a[href]") : null;
			const href = link?.href;
			if (!(link && typeof href === "string") || link.getAttribute("target") || link.getAttribute("download") !== null) {
				return;
			}
			let url: URL;
			try {
				url = new URL(href, win.location.origin);
			} catch {
				return;
			}
			if (url.origin !== win.location.origin) {
				return;
			}
			event.preventDefault();
			event.stopImmediatePropagation();
			win.location.assign(url.href);
		}) as (event: never) => void,
		true
	);
	win.setInterval(() => {
		if (hidden()) {
			return;
		}
		if (waiting === null && now() - lastCheck >= timing.check) {
			check();
		} else {
			settle();
		}
	}, timing.tick);
	check();
}

const BACKSLASH = String.fromCharCode(92);

/** The inline script that starts freshBuild for a build, for a <script> at the top of each page. */
export function freshBuildScript(build: string): string {
	const id = JSON.stringify(build).replaceAll("<", `${BACKSLASH}u003c`);
	const helpers = `{claim:${claimReload},deployed:${deployedBuild},editable:${isEditable},isBuilt:${isBuiltCodeUrl},isStale:${isStaleCodeError}}`;
	return `(${freshBuild})(window,${id},${helpers},${JSON.stringify(TIMING)},Date.now);`;
}

/** The build id the pages were built with: AOT_BUILD_ID from tools/web.ts, else "dev". */
export function buildIdFromEnv(env: Record<string, string | undefined>): string {
	const id = env.AOT_BUILD_ID?.trim();
	return id && /^[\w.-]{1,80}$/.test(id) ? id : DEV_BUILD;
}
