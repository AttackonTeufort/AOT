import { describe, expect, test } from "bun:test";

import {
	type ErrorReport,
	errorReport,
	errorReportScript,
	errorReportScriptFromEnv,
	newErrorId,
	type ReportWindow,
	reportBuild,
	TRACE_URL,
} from "./error-report";

/** A window that keeps its listeners and the beacons it was asked to send. */
function fakeWindow() {
	const listeners = new Map<string, ((event: never) => void)[]>();
	const beacons: { body: Promise<string>; url: string }[] = [];
	const logged: string[] = [];
	const win: ReportWindow = {
		addEventListener: (type, listener) => {
			listeners.set(type, [...(listeners.get(type) ?? []), listener]);
		},
		console: { info: (line: string) => logged.push(line) },
		innerHeight: 844,
		innerWidth: 390,
		location: { origin: "https://aot.titan.tf", pathname: "/docs/servers/" },
		matchMedia: () => ({ matches: true }),
		navigator: {
			language: "en-SG",
			sendBeacon: (url, data) => {
				beacons.push({ body: data.text(), url });
				return true;
			},
			userAgent: "Mozilla/5.0 (iPhone)",
		},
	};
	const fire = (type: string, event: unknown) => {
		for (const listener of listeners.get(type) ?? []) {
			listener(event as never);
		}
	};
	return { beacons, fire, logged, win };
}

const BUILD = reportBuild("b42", "4fc7634aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "1.1.2");

async function reports(beacons: { body: Promise<string> }[]): Promise<ErrorReport[]> {
	return Promise.all(beacons.map(async (beacon) => JSON.parse(await beacon.body)));
}

describe("error ids", () => {
	test("read as E- and 8 letters or digits the trace store takes", () => {
		let seed = 0;
		for (let index = 0; index < 200; index += 1) {
			const id = newErrorId(() => {
				seed = (seed * 9301 + 49_297) % 233_280;
				return seed / 233_280;
			});
			expect(id).toMatch(/^E-[2-9A-Z]{8}$/);
			expect(id).not.toMatch(/[01IO]/);
		}
	});
});

describe("the catcher", () => {
	test("sends a window error with its stack, build, browser and last steps", async () => {
		const page = fakeWindow();
		errorReport(page.win, TRACE_URL, BUILD, "aot-site", () => "E-ABCD2345", () => 1000);
		page.fire("click", {
			target: {
				closest: () => ({ getAttribute: () => "My profile", tagName: "A", textContent: "Server setup" }),
			},
		});
		const error = new Error("map list is empty");
		page.fire("error", { error, message: "Uncaught Error: map list is empty" });
		const [sent] = await reports(page.beacons);
		expect(page.beacons[0]?.url).toBe(TRACE_URL);
		expect(sent).toMatchObject({
			build: { commit: "4fc7634aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", id: "b42", version: "1.1.2" },
			client: { lang: "en-SG", theme: "dark", ua: "Mozilla/5.0 (iPhone)", viewport: "390x844" },
			errorId: "E-ABCD2345",
			kind: "error",
			message: "Uncaught Error: map list is empty",
			route: "/docs/servers/",
			source: "aot-site",
			url: "https://aot.titan.tf/docs/servers/",
		});
		expect(sent?.stack).toContain("map list is empty");
		expect(sent?.breadcrumbs.map((crumb) => [crumb.type, crumb.text])).toEqual([
			["page", "/docs/servers/"],
			["click", "a"],
		]);
		expect(JSON.stringify(sent)).not.toMatch(/Server setup|My profile/);
		expect(page.logged).toEqual(["Error E-ABCD2345: quote this id when you report the problem."]);
	});

	test("sends a rejection and skips noise and repeats", async () => {
		const page = fakeWindow();
		let clock = 0;
		const send = errorReport(page.win, TRACE_URL, BUILD, "aot-site", () => "E-ZZZZ2222", () => clock);
		page.fire("unhandledrejection", { reason: "fetch failed" });
		page.fire("unhandledrejection", { reason: "fetch failed" });
		expect(send("error", "ResizeObserver loop completed with undelivered notifications.")).toBeNull();
		expect(send("error", "Script error.")).toBeNull();
		clock = 11_000;
		page.fire("unhandledrejection", { reason: "fetch failed" });
		const sent = await reports(page.beacons);
		expect(sent.map((report) => [report.kind, report.message])).toEqual([
			["unhandled", "fetch failed"],
			["unhandled", "fetch failed"],
		]);
	});

	test("stops after 10 errors in one page load", () => {
		const page = fakeWindow();
		const send = errorReport(page.win, TRACE_URL, BUILD, "aot-site", () => "E-AAAA2222", () => 0);
		for (let index = 0; index < 15; index += 1) {
			send("error", `error ${index}`);
		}
		expect(page.beacons).toHaveLength(10);
	});

	test("a browser without sendBeacon still logs the id", () => {
		const page = fakeWindow();
		page.win.navigator.sendBeacon = undefined;
		const send = errorReport(page.win, TRACE_URL, BUILD, "aot-site", () => "E-BBBB3333", () => 0);
		expect(send("error", "boom")).toBe("E-BBBB3333");
		expect(page.logged).toHaveLength(1);
	});
});

describe("the inline script", () => {
	test("is only in production builds", () => {
		expect(errorReportScriptFromEnv({ NODE_ENV: "production" })).toContain(JSON.stringify(TRACE_URL));
		expect(errorReportScriptFromEnv({ NODE_ENV: "development" })).toBe("");
		expect(errorReportScriptFromEnv({})).toBe("");
	});

	test("is one call with the build and runs on its own", () => {
		const script = errorReportScript(reportBuild("b</script>", null, null));
		expect(script).not.toContain("</script>");
		expect(script).toContain(JSON.stringify(TRACE_URL));
		const page = fakeWindow();
		new Function("window", "Date", script)(page.win, Date);
		page.fire("error", { error: new Error("from the page"), message: "from the page" });
		expect(page.beacons).toHaveLength(1);
	});
});
