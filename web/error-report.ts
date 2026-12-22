// Sends the browser errors of aot.titan.tf (the landing in site/ and the docs
// in docs/) to Renown's trace store, where Renown staff search them by error
// id, page and time next to the AOT game server's own errors (Admin, Trace on
// renown.tf, kept 30 days). Each error gets an id a player can read out
// ("E-" and 8 letters or digits); the page prints it in the console.
//
// What is sent: the message and stack, the page's path (never its query or
// hash, which could hold a token), this build (fresh-build.ts and
// build-info.ts), the browser, screen size, theme and language, and the
// visitor's last 20 steps on the page (pages shown, and that a link or button
// was clicked, never which one or its text). No cookies, no form text, nothing
// typed. Only production builds have the catcher.
//
// It goes with sendBeacon as text, so it needs no preflight and leaves even
// while the page unloads; the API lets this one path through from our other
// sites. At most 10 errors per page load, and one message once per 10 s.
//
// Like fresh-build.ts, every function here uses nothing outside its own body
// and its arguments: errorReportScript sends their text to the page.

import { buildInfoFromEnv } from "./build-info";
import { buildIdFromEnv } from "./fresh-build";

/** Where the errors go: Renown's API (apps/server routes/trace.ts there). */
export const TRACE_URL = "https://api.renown.tf/api/renown/trace/client";

/** The source the trace store files them under. */
export type ReportSource = "aot-site";

/** The build a page is, as the trace store reads it. */
export interface ReportBuild {
	commit?: string;
	id: string;
	version?: string;
}

/** One error as the API takes it (clientErrorSchema in trace-schemas.ts there). */
export interface ErrorReport {
	breadcrumbs: { at: number; text: string; type: string }[];
	build: ReportBuild;
	client: { lang: string; theme: string; ua: string; viewport: string };
	errorId: string;
	kind: "error" | "unhandled";
	message: string;
	route: string;
	source: ReportSource;
	stack?: string;
	url: string;
}

/** The part of window the catcher uses, so tests can hand it a fake one. */
export interface ReportWindow {
	addEventListener: (
		type: string,
		listener: (event: never) => void,
		options?: boolean | AddEventListenerOptions
	) => void;
	console: Pick<Console, "info">;
	innerHeight: number;
	innerWidth: number;
	location: { origin: string; pathname: string };
	matchMedia?: (query: string) => { matches: boolean };
	navigator: {
		language: string;
		sendBeacon?: (url: string, data: Blob) => boolean;
		userAgent: string;
	};
}

/** A new error id: "E-" and 8 of the letters and digits people do not mix up. */
export function newErrorId(random: () => number): string {
	const alphabet = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
	let id = "E-";
	for (let index = 0; index < 8; index += 1) {
		id += alphabet[Math.floor(random() * alphabet.length)];
	}
	return id;
}

/** The build fields the trace store takes, from the build id and build info. */
export function reportBuild(id: string, commit: string | null, version: string | null): ReportBuild {
	return {
		...(commit ? { commit: commit.slice(0, 64) } : {}),
		id: id.slice(0, 64),
		...(version ? { version: version.slice(0, 32) } : {}),
	};
}

/**
 * Starts the catcher on a page: keeps the visitor's last steps and sends each
 * window error and unhandled rejection. Answers the function that sends one
 * (the listeners call it; tests call it too).
 */
export function errorReport(
	win: ReportWindow,
	url: string,
	build: ReportBuild,
	source: ReportSource,
	makeId: (random: () => number) => string,
	now: () => number
): (kind: ErrorReport["kind"], message: string, stack?: string) => string | null {
	const ignored = /ResizeObserver loop|^Script error\.?$|(?:chrome|moz|safari(?:-web)?)-extension:\/\//;
	const crumbs: ErrorReport["breadcrumbs"] = [];
	const seen = new Map<string, number>();
	let sent = 0;
	const crumb = (type: string, text: string) => {
		crumbs.push({ at: now(), text: text.replace(/\s+/g, " ").trim().slice(0, 300), type });
		if (crumbs.length > 20) {
			crumbs.shift();
		}
	};
	crumb("page", win.location.pathname);
	win.addEventListener("popstate", () => crumb("page", win.location.pathname));
	win.addEventListener(
		"click",
		(event: MouseEvent) => {
			const target = event.target as { closest?: (selector: string) => Element | null } | null;
			const hit = target?.closest?.("a,button,summary,[role=button]");
			if (hit) {
				crumb("click", hit.tagName.toLowerCase());
			}
		},
		{ capture: true, passive: true }
	);
	const send = (kind: ErrorReport["kind"], message: string, stack?: string): string | null => {
		const text = message || "Unknown error";
		if (sent >= 10 || ignored.test(text) || (stack !== undefined && ignored.test(stack))) {
			return null;
		}
		const at = now();
		const last = seen.get(text);
		if (last !== undefined && at - last < 10_000) {
			return null;
		}
		seen.set(text, at);
		sent += 1;
		const errorId = makeId(Math.random);
		const path = win.location.pathname;
		const report: ErrorReport = {
			breadcrumbs: crumbs.slice(),
			build,
			client: {
				lang: win.navigator.language.slice(0, 20),
				theme: win.matchMedia?.("(prefers-color-scheme: dark)").matches ? "dark" : "light",
				ua: win.navigator.userAgent.slice(0, 400),
				viewport: `${win.innerWidth}x${win.innerHeight}`,
			},
			errorId,
			kind,
			message: text.slice(0, 2000),
			route: path.slice(0, 300),
			source,
			...(stack ? { stack: stack.slice(0, 16_000) } : {}),
			url: (win.location.origin + path).slice(0, 600),
		};
		try {
			win.navigator.sendBeacon?.(url, new Blob([JSON.stringify(report)], { type: "text/plain" }));
		} catch {
			// A browser that refuses the beacon loses this report; the page goes on.
		}
		win.console.info(`Error ${errorId}: quote this id when you report the problem.`);
		return errorId;
	};
	win.addEventListener("error", (event: ErrorEvent) => {
		if (event.error || event.message) {
			send("error", String(event.message || event.error), event.error?.stack);
		}
	});
	win.addEventListener("unhandledrejection", (event: PromiseRejectionEvent) => {
		const reason = event.reason;
		send("unhandled", reason instanceof Error ? reason.message : String(reason), reason?.stack);
	});
	return send;
}

/** The inline script that starts the catcher, for a page's <head>. */
export function errorReportScript(build: ReportBuild): string {
	const json = (value: unknown) => JSON.stringify(value).replaceAll("<", "\\u003c");
	return `(${errorReport})(window,${json(TRACE_URL)},${json(build)},"aot-site",${newErrorId},Date.now);`;
}

/**
 * The script for this build, from the environment tools/web.ts gives both
 * builds. Empty outside a production build: a developer's own errors stay on
 * their computer.
 */
export function errorReportScriptFromEnv(env: Record<string, string | undefined>): string {
	if (env.NODE_ENV !== "production") {
		return "";
	}
	const info = buildInfoFromEnv(env);
	return errorReportScript(reportBuild(buildIdFromEnv(env), info.commit, info.version));
}
