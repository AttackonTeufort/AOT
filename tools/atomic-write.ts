// Files and folders written all at once. Each is written next to its place
// under a name of its own and renamed into place only when complete, so a
// server or a build that reads it, a crash or a full disk half way, never
// sees half a file: it sees the old one or the new one.

import { randomUUID } from "node:crypto";
import { existsSync } from "node:fs";
import { chmod, link, mkdir, open, readFile, rename, rm, stat } from "node:fs/promises";
import { dirname } from "node:path";

/** The permission bits of the file at path, or null when there is none. */
async function modeOf(path: string): Promise<number | null> {
	try {
		return (await stat(path)).mode & 0o7777;
	} catch {
		return null;
	}
}

/**
 * Writes a file all at once. exclusive: only when there is no such file yet,
 * checked and created in one step, so of two writers at once one wins and the
 * other gets an error with code EEXIST, instead of both passing a check and
 * the second overwriting the first.
 *
 * The staging copy is created new (never an existing file or link of that
 * name) with the mode of the file it replaces, so a private file is never
 * readable to others for a moment, and it is removed when any step fails.
 */
export async function writeFileAtomic(path: string, content: string | Uint8Array, options: { exclusive?: boolean } = {}): Promise<void> {
	await mkdir(dirname(path), { recursive: true });
	const staging = `${path}.part-${randomUUID()}`;
	const mode = await modeOf(path);
	try {
		const file = await open(staging, "wx", mode ?? 0o666);
		try {
			await file.writeFile(content);
		} finally {
			await file.close();
		}
		// The mode given to open is narrowed by the umask: set it exactly.
		if (mode !== null) {
			await chmod(staging, mode);
		}
		if (options.exclusive) {
			// A hard link fails when the name is taken, and never replaces it.
			await link(staging, path);
		} else {
			await rename(staging, path);
		}
	} finally {
		await rm(staging, { force: true });
	}
}

const queues = new Map<string, Promise<unknown>>();

/** Runs the jobs given for one key one after another, in this process. */
export function serialized<T>(key: string, job: () => Promise<T>): Promise<T> {
	const before = queues.get(key) ?? Promise.resolve();
	const run = before.then(job, job);
	const settled = run.then(
		() => undefined,
		() => undefined
	);
	queues.set(key, settled);
	void settled.then(() => {
		if (queues.get(key) === settled) {
			queues.delete(key);
		}
	});
	return run;
}

const readText = async (path: string): Promise<string | null> => (existsSync(path) ? readFile(path, "utf8") : null);

/**
 * Read, change and write a text file, applied once per call even with other
 * writers: calls in this process wait their turn, and a file another process
 * changed between the read and the write is read and changed again (a
 * conditional write). change gets the text, null for no file, and returns the
 * new text. Returns the text before and after.
 */
export function updateFileAtomic(path: string, change: (current: string | null) => string): Promise<{ before: string | null; after: string }> {
	return serialized(path, async () => {
		for (let attempt = 1; ; attempt++) {
			const before = await readText(path);
			const after = change(before);
			if (after === before) {
				return { after, before };
			}
			// Another process wrote in between: start from its text.
			if ((await readText(path)) !== before && attempt < 5) {
				continue;
			}
			await writeFileAtomic(path, after);
			return { after, before };
		}
	});
}

/**
 * Replaces `folder` with what `fill` writes into an empty staging folder.
 * Two runs at once (two builds filling the same cache) both end with one
 * complete folder: the one that renames first stays, the other's copy is
 * dropped.
 */
export async function replaceFolder(folder: string, fill: (staging: string) => Promise<void>): Promise<void> {
	const staging = `${folder}.part-${randomUUID()}`;
	await mkdir(staging, { recursive: true });
	try {
		await fill(staging);
		await rm(folder, { force: true, recursive: true });
		try {
			await rename(staging, folder);
		} catch (error) {
			// A parallel run moved its complete copy in between the two steps.
			if (!existsSync(folder)) {
				throw error;
			}
		}
	} finally {
		// Gone after the rename; otherwise the half-filled or extra copy.
		await rm(staging, { force: true, recursive: true });
	}
}
