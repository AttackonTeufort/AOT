import { expect, test } from "bun:test";

import { fetchWithRetry, isRetryableStatus } from "./fetch-retry";

/** A fake server answering from a script: a status, or "drop" for a network error. */
function server(script: readonly (number | "drop")[]) {
	const calls: RequestInit[] = [];
	const fetcher = async (_url: string, init: RequestInit) => {
		calls.push(init);
		const next = script[Math.min(calls.length - 1, script.length - 1)];
		if (next === "drop") {
			throw new TypeError("fetch failed");
		}
		return new Response(`answer ${calls.length}`, { status: next });
	};
	const pauses: number[] = [];
	const sleep = async (milliseconds: number) => {
		pauses.push(milliseconds);
	};
	return { calls, fetcher, pauses, sleep };
}

test("a busy server is asked again with a doubling pause", async () => {
	const fake = server([503, 429, 200]);
	const response = await fetchWithRetry("https://example.test/x", {}, { delayMs: 10, fetcher: fake.fetcher, sleep: fake.sleep });
	expect(response.status).toBe(200);
	expect(await response.text()).toBe("answer 3");
	expect(fake.calls.length).toBe(3);
	expect(fake.pauses).toEqual([10, 20]);
});

test("a dropped connection is tried again", async () => {
	const fake = server(["drop", 200]);
	const response = await fetchWithRetry("https://example.test/x", {}, { fetcher: fake.fetcher, sleep: fake.sleep });
	expect(response.status).toBe(200);
	expect(fake.calls.length).toBe(2);
});

test("an answer that is not a busy server comes back at once", async () => {
	for (const status of [200, 304, 400, 404]) {
		const fake = server([status]);
		const response = await fetchWithRetry("https://example.test/x", {}, { fetcher: fake.fetcher, sleep: fake.sleep });
		expect(response.status).toBe(status);
		expect(fake.calls.length).toBe(1);
	}
});

test("after the last try a busy answer is returned and a network error throws", async () => {
	const busy = server([500]);
	const response = await fetchWithRetry("https://example.test/x", {}, { attempts: 3, fetcher: busy.fetcher, sleep: busy.sleep });
	expect(response.status).toBe(500);
	expect(busy.calls.length).toBe(3);

	const down = server(["drop"]);
	await expect(fetchWithRetry("https://example.test/x", {}, { attempts: 3, fetcher: down.fetcher, sleep: down.sleep })).rejects.toThrow(
		"https://example.test/x: fetch failed (3 tries)"
	);
	expect(down.calls.length).toBe(3);
});

test("a server that never answers runs out of time on every try", async () => {
	let calls = 0;
	const hanging = (_url: string, init: RequestInit) =>
		new Promise<Response>((_, reject) => {
			calls++;
			init.signal?.addEventListener("abort", () => reject(init.signal?.reason));
		});
	const started = Date.now();
	await expect(fetchWithRetry("https://example.test/x", {}, { attempts: 2, delayMs: 1, fetcher: hanging, timeoutMs: 30 })).rejects.toThrow(
		"no answer in 30 ms (2 tries)"
	);
	expect(calls).toBe(2);
	expect(Date.now() - started).toBeLessThan(2000);
});

test("the caller's own abort is not tried again", async () => {
	const controller = new AbortController();
	controller.abort();
	const fake = server(["drop", 200]);
	await expect(fetchWithRetry("https://example.test/x", { signal: controller.signal }, { fetcher: fake.fetcher, sleep: fake.sleep })).rejects.toThrow(
		"(1 try)"
	);
	expect(fake.calls.length).toBe(1);
});

test("busy statuses", () => {
	expect([408, 429, 500, 502, 503, 504].every(isRetryableStatus)).toBe(true);
	expect([200, 301, 400, 401, 403, 404].some(isRetryableStatus)).toBe(false);
});
