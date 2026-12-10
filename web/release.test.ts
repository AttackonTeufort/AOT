import { describe, expect, test } from "bun:test";

import { liveRelease, RELEASE_MAX_AGE_MS, type ReleaseStore, releaseIn, releaseLabel } from "./release";

const ZIP = "https://github.com/AttackonTeufort/AOT/releases/download/v1.2.0/aot-1.2.0.zip";
const ANSWER = {
	assets: [{ browser_download_url: `${ZIP}.sha256` }, { browser_download_url: ZIP }],
	tag_name: "v1.2.0",
};

function memoryStore(): ReleaseStore {
	const keys = new Map<string, string>();
	return {
		getItem: (key) => keys.get(key) ?? null,
		setItem: (key, value) => {
			keys.set(key, value);
		},
	};
}

function github(answer: unknown, ok = true) {
	let calls = 0;
	const get = () => {
		calls++;
		return Promise.resolve({ json: () => Promise.resolve(answer), ok } as Response);
	};
	return { calls: () => calls, get };
}

describe("the Install button", () => {
	test("the release in GitHub's answer: its version and its zip", () => {
		expect(releaseIn(ANSWER)).toEqual({ version: "1.2.0", zip: ZIP });
		expect(releaseIn({ ...ANSWER, tag_name: "2.0.0" })).toEqual({ version: "2.0.0", zip: ZIP });
	});

	test("no release without a tag, a zip of this repository or a published state", () => {
		expect(releaseIn(null)).toBeNull();
		expect(releaseIn({ message: "Not Found" })).toBeNull();
		expect(releaseIn({ ...ANSWER, assets: [] })).toBeNull();
		expect(releaseIn({ ...ANSWER, assets: [{ browser_download_url: `${ZIP}.sha256` }] })).toBeNull();
		expect(releaseIn({ ...ANSWER, assets: [{ browser_download_url: "https://example.com/aot.zip" }] })).toBeNull();
		expect(releaseIn({ ...ANSWER, draft: true })).toBeNull();
		expect(releaseIn({ ...ANSWER, tag_name: "" })).toBeNull();
	});

	test("screen readers hear the version", () => {
		expect(releaseLabel({ version: "1.2.0", zip: ZIP })).toBe(
			"Install Attack on Teufort: download version 1.2.0 as a zip",
		);
	});

	test("an open page asks GitHub once an hour", async () => {
		const store = memoryStore();
		const hub = github(ANSWER);
		expect(await liveRelease(store, 1000, hub.get)).toEqual({ version: "1.2.0", zip: ZIP });
		expect(await liveRelease(store, 1000 + RELEASE_MAX_AGE_MS - 1, hub.get)).toEqual({ version: "1.2.0", zip: ZIP });
		expect(hub.calls()).toBe(1);
		await liveRelease(store, 1000 + RELEASE_MAX_AGE_MS, hub.get);
		expect(hub.calls()).toBe(2);
	});

	test("no release, or no answer, is not kept and shows nothing", async () => {
		const store = memoryStore();
		expect(await liveRelease(store, 1000, github({ message: "Not Found" }, false).get)).toBeNull();
		const hub = github(ANSWER);
		expect(await liveRelease(store, 2000, hub.get)).toEqual({ version: "1.2.0", zip: ZIP });
		expect(hub.calls()).toBe(1);
	});

	test("a broken cache entry asks GitHub again", async () => {
		const store = memoryStore();
		store.setItem("aot-github-release", JSON.stringify({ at: 1000, release: { version: "1.0.0", zip: "https://example.com/x.zip" } }));
		const hub = github(ANSWER);
		expect(await liveRelease(store, 1500, hub.get)).toEqual({ version: "1.2.0", zip: ZIP });
		expect(hub.calls()).toBe(1);
	});
});
