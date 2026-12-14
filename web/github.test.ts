import { describe, expect, test } from "bun:test";

import { liveStars, STARS_MAX_AGE_MS, type StarsStore, starsIn, starsLabel, starsText } from "./github";

function memoryStore(): StarsStore {
	const keys = new Map<string, string>();
	return {
		getItem: (key) => keys.get(key) ?? null,
		setItem: (key, value) => {
			keys.set(key, value);
		},
	};
}

function github(stars: unknown, ok = true) {
	let calls = 0;
	const get = () => {
		calls++;
		return Promise.resolve({ json: () => Promise.resolve({ stargazers_count: stars }), ok } as Response);
	};
	return { calls: () => calls, get };
}

describe("the GitHub button", () => {
	test("the count in GitHub's answer", () => {
		expect(starsIn({ stargazers_count: 12 })).toBe(12);
		expect(starsIn({ stargazers_count: -1 })).toBeNull();
		expect(starsIn({ stargazers_count: "12" })).toBeNull();
		expect(starsIn(null)).toBeNull();
	});

	test("no count or none invites a star, others show as they are", () => {
		expect(starsText(null)).toBe("Star");
		expect(starsText(0)).toBe("Star");
		expect(starsText(7)).toBe("7");
		expect(starsText(1000)).toBe("1k");
		expect(starsText(1234)).toBe("1.2k");
	});

	test("screen readers hear the count", () => {
		expect(starsLabel(null)).toBe("Attack on Teufort on GitHub");
		expect(starsLabel(1)).toBe("Attack on Teufort on GitHub, 1 star");
		expect(starsLabel(0)).toBe("Attack on Teufort on GitHub, 0 stars");
	});

	test("an open page asks GitHub at most once an hour", async () => {
		const store = memoryStore();
		const first = github(5);
		expect(await liveStars(store, 1000, first.get)).toBe(5);
		const second = github(6);
		expect(await liveStars(store, 1000 + STARS_MAX_AGE_MS - 1, second.get)).toBe(5);
		expect(second.calls()).toBe(0);
		expect(await liveStars(store, 1000 + STARS_MAX_AGE_MS, second.get)).toBe(6);
		expect(second.calls()).toBe(1);
	});

	test("buttons that ask at the same time share one question", async () => {
		const store = memoryStore();
		const answer = github(4);
		const counts = await Promise.all([1, 2, 3].map(() => liveStars(store, 1000, answer.get)));
		expect(counts).toEqual([4, 4, 4]);
		expect(answer.calls()).toBe(1);
		const later = github(8);
		expect(await liveStars(memoryStore(), 1000, later.get)).toBe(8);
		expect(later.calls()).toBe(1);
	});

	test("GitHub not answering gives null and keeps nothing", async () => {
		const store = memoryStore();
		expect(await liveStars(store, 1000, github(5, false).get)).toBeNull();
		const later = github(9);
		expect(await liveStars(store, 2000, later.get)).toBe(9);
		expect(later.calls()).toBe(1);
	});
});
