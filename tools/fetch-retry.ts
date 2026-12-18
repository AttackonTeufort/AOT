// One HTTP request with a time limit, tried again with a growing pause when
// the network fails, the time runs out or the server is busy (429, 5xx).
// Used by every build tool that downloads something (tools/sourcemod.ts,
// tools/workshop-maps.ts, site/scripts/wiki-api.ts), so a slow or flaky
// server delays a build instead of hanging it or failing it at once.

export interface RetryOptions {
	/** Tries in all, the first one included. */
	readonly attempts?: number;
	/** Time limit of one try, headers and body, in milliseconds. */
	readonly timeoutMs?: number;
	/** Pause before the second try; it doubles before each next one. */
	readonly delayMs?: number;
	/** For tests: the fetch and the pause used. */
	readonly fetcher?: (url: string, init: RequestInit) => Promise<Response>;
	readonly sleep?: (milliseconds: number) => Promise<void>;
}

export const RETRY_DEFAULTS = { attempts: 4, delayMs: 1000, timeoutMs: 30_000 } as const;

/** A busy server: worth asking again after a pause. */
export const isRetryableStatus = (status: number): boolean => status === 408 || status === 429 || status >= 500;

const pause = (milliseconds: number) => new Promise<void>((done) => setTimeout(done, milliseconds));

/**
 * fetch(url, init) with a time limit per try and up to `attempts` tries.
 * Returns the first answer that is not a busy server (a 404 comes back as it
 * is, for the caller), or the last busy answer. Throws when the last try
 * failed on the network or ran out of time.
 */
export async function fetchWithRetry(url: string, init: RequestInit = {}, options: RetryOptions = {}): Promise<Response> {
	const attempts = Math.max(1, options.attempts ?? RETRY_DEFAULTS.attempts);
	const timeoutMs = options.timeoutMs ?? RETRY_DEFAULTS.timeoutMs;
	const delayMs = options.delayMs ?? RETRY_DEFAULTS.delayMs;
	const fetcher = options.fetcher ?? ((target: string, request: RequestInit) => fetch(target, request));
	const sleep = options.sleep ?? pause;
	for (let attempt = 1; ; attempt++) {
		const timeout = AbortSignal.timeout(timeoutMs);
		const signal = init.signal ? AbortSignal.any([init.signal, timeout]) : timeout;
		try {
			const response = await fetcher(url, { ...init, signal });
			if (!isRetryableStatus(response.status) || attempt >= attempts) {
				return response;
			}
			// The busy answer's body is not read; free it.
			await response.body?.cancel().catch(() => undefined);
		} catch (error) {
			// The caller's own abort is not retried.
			if (init.signal?.aborted || attempt >= attempts) {
				const reason = timeout.aborted ? `no answer in ${timeoutMs} ms` : error instanceof Error ? error.message : String(error);
				throw new Error(`${url}: ${reason} (${attempt} ${attempt === 1 ? "try" : "tries"})`, { cause: error });
			}
		}
		await sleep(delayMs * 2 ** (attempt - 1));
	}
}
