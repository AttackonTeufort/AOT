import { describe, expect, test } from "bun:test";

import {
	buildIdFromEnv,
	claimReload,
	deployedBuild,
	freshBuildScript,
	isBuiltCodeUrl,
	isEditable,
	isStaleCodeError,
	type ReloadMarks,
} from "./fresh-build";

function memoryMarks(): ReloadMarks & { keys: Map<string, string> } {
	const keys = new Map<string, string>();
	return {
		getItem: (key) => keys.get(key) ?? null,
		keys,
		setItem: (key, value) => {
			keys.set(key, value);
		},
	};
}

describe("the rules", () => {
	test("a reload is claimed once per reason and build", () => {
		const marks = memoryMarks();
		expect(claimReload(marks, "deploy", "b2")).toBe(true);
		expect(claimReload(marks, "deploy", "b2")).toBe(false);
		expect(claimReload(marks, "deploy", "b3")).toBe(true);
		expect(claimReload(marks, "stale-code", "b2")).toBe(true);
	});

	test("storage that throws claims nothing", () => {
		const broken: ReloadMarks = {
			getItem: () => {
				throw new Error("denied");
			},
			setItem: () => undefined,
		};
		expect(claimReload(broken, "deploy", "b2")).toBe(false);
	});

	test("chunk errors are stale code, other errors are not", () => {
		expect(isStaleCodeError({ name: "ChunkLoadError" })).toBe(true);
		expect(isStaleCodeError(new Error("Loading chunk 123 failed."))).toBe(true);
		expect(isStaleCodeError("Failed to fetch dynamically imported module: /x.js")).toBe(true);
		expect(isStaleCodeError(new Error("x is not a function"))).toBe(false);
		expect(isStaleCodeError(null)).toBe(false);
	});

	test("built code of the landing and the docs, on this host only", () => {
		const origin = "https://aot.titan.tf";
		expect(isBuiltCodeUrl("/_next/static/chunks/a.js", origin)).toBe(true);
		expect(isBuiltCodeUrl("https://aot.titan.tf/docs/_next/static/chunks/a.css", origin)).toBe(true);
		expect(isBuiltCodeUrl("/assets/maps/ctf_2fort.webp", origin)).toBe(false);
		expect(isBuiltCodeUrl("https://example.com/_next/static/a.js", origin)).toBe(false);
	});

	test("version.json answers", () => {
		expect(deployedBuild({ build: "abc-1" })).toBe("abc-1");
		expect(deployedBuild({ build: "" })).toBeNull();
		expect(deployedBuild({ build: 4 })).toBeNull();
		expect(deployedBuild(null)).toBeNull();
	});

	test("text fields hold a reload", () => {
		expect(isEditable({ tagName: "input" })).toBe(true);
		expect(isEditable({ isContentEditable: true, tagName: "DIV" })).toBe(true);
		expect(isEditable({ tagName: "A" })).toBe(false);
		expect(isEditable(null)).toBe(false);
	});

	test("build ids come from AOT_BUILD_ID, else dev", () => {
		expect(buildIdFromEnv({ AOT_BUILD_ID: "0b83a92-20261210T001500Z" })).toBe("0b83a92-20261210T001500Z");
		expect(buildIdFromEnv({ AOT_BUILD_ID: "<script>" })).toBe("dev");
		expect(buildIdFromEnv({})).toBe("dev");
	});
});

type Listener = (event: Record<string, unknown>) => void;

/** A page running the real inline script, with a clock, a tab and /version.json under the test's control. */
function page(build: string, deployed: string) {
	const listeners = new Map<string, Listener[]>();
	const on = (type: string, listener: Listener) => {
		listeners.set(type, [...(listeners.get(type) ?? []), listener]);
	};
	const state = {
		active: null as { tagName: string } | null,
		assigned: [] as string[],
		clock: 1_000_000,
		deployed,
		fetches: 0,
		reloads: 0,
		tick: (() => undefined) as () => void,
		visibility: "visible",
	};
	const marks = memoryMarks();
	const win = {
		addEventListener: on,
		document: {
			get activeElement() {
				return state.active;
			},
			addEventListener: on,
			get visibilityState() {
				return state.visibility;
			},
		},
		fetch: () => {
			state.fetches++;
			return Promise.resolve({ json: () => Promise.resolve({ build: state.deployed }), ok: true });
		},
		location: {
			assign: (url: string) => state.assigned.push(url),
			origin: "https://aot.titan.tf",
			reload: () => {
				state.reloads++;
			},
		},
		sessionStorage: marks,
		setInterval: (callback: () => void) => {
			state.tick = callback;
			return 1;
		},
	};
	const script = freshBuildScript(build).replace(/,Date\.now\);$/, ",() => state.clock);");
	new Function("window", "state", script)(win, state);
	const fire = (type: string, event: Record<string, unknown> = {}) => {
		for (const listener of listeners.get(type) ?? []) {
			listener(event);
		}
	};
	const settled = () => new Promise((resolve) => setTimeout(resolve, 0));
	return { fire, marks, settled, state };
}

describe("the inline script", () => {
	test("the same build: no reload", async () => {
		const { settled, state } = page("b1", "b1");
		await settled();
		expect(state.fetches).toBe(1);
		state.visibility = "hidden";
		state.tick();
		expect(state.reloads).toBe(0);
	});

	test("a new deploy reloads once the tab is hidden, and only once", async () => {
		const { fire, settled, state } = page("b1", "b2");
		await settled();
		expect(state.reloads).toBe(0);
		state.visibility = "hidden";
		fire("visibilitychange");
		expect(state.reloads).toBe(1);
		state.visibility = "visible";
		state.clock += 60_000;
		fire("focus");
		await settled();
		state.visibility = "hidden";
		fire("visibilitychange");
		expect(state.reloads).toBe(1);
	});

	test("a new deploy waits while the search box has the focus", async () => {
		const { fire, settled, state } = page("b1", "b2");
		await settled();
		state.active = { tagName: "INPUT" };
		state.visibility = "hidden";
		fire("visibilitychange");
		expect(state.reloads).toBe(0);
		state.active = null;
		fire("visibilitychange");
		expect(state.reloads).toBe(1);
	});

	test("a new deploy reloads a shown tab after 15 minutes without input", async () => {
		const { fire, settled, state } = page("b1", "b2");
		await settled();
		state.clock += 14 * 60_000;
		state.tick();
		expect(state.reloads).toBe(0);
		fire("keydown");
		state.clock += 14 * 60_000;
		state.tick();
		expect(state.reloads).toBe(0);
		state.clock += 2 * 60_000;
		state.tick();
		expect(state.reloads).toBe(1);
	});

	test("after a new deploy, the next link of the site loads in full", async () => {
		const { fire, settled, state } = page("b1", "b2");
		await settled();
		let prevented = false;
		const link = (href: string, target: string | null = null) => ({
			closest: () => ({ getAttribute: (name: string) => (name === "target" ? target : null), href }),
		});
		const click = (target: unknown) =>
			fire("click", {
				button: 0,
				preventDefault: () => {
					prevented = true;
				},
				stopImmediatePropagation: () => undefined,
				target,
			});
		click(link("https://github.com/AttackonTeufort/AOT", "_blank"));
		click(link("https://example.com/"));
		expect(state.assigned).toEqual([]);
		click(link("https://aot.titan.tf/docs/waves/"));
		expect(prevented).toBe(true);
		expect(state.assigned).toEqual(["https://aot.titan.tf/docs/waves/"]);
	});

	test("code that fails to load reloads once", async () => {
		const { fire, state } = page("b1", "b1");
		fire("error", { target: { src: "https://aot.titan.tf/_next/static/chunks/gone.js", tagName: "SCRIPT" } });
		fire("unhandledrejection", { reason: { name: "ChunkLoadError" } });
		expect(state.reloads).toBe(1);
		fire("error", { target: { src: "https://aot.titan.tf/assets/x.webp", tagName: "IMG" } });
		expect(state.reloads).toBe(1);
	});

	test("a dev build does nothing", () => {
		const { state } = page("dev", "b2");
		expect(state.fetches).toBe(0);
	});

	test("the build id cannot close the script tag", () => {
		expect(freshBuildScript("</script>")).not.toContain("</script>");
	});
});
