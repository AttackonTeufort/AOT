import { afterEach, beforeEach, expect, test } from "bun:test";
import { mkdirSync, writeFileSync } from "node:fs";
import { chmod, mkdtemp, readdir, readFile, rm, stat, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";

import { replaceFolder, serialized, updateFileAtomic, writeFileAtomic } from "./atomic-write";

let root = "";

beforeEach(async () => {
	root = await mkdtemp(join(tmpdir(), "aot-atomic-"));
});

afterEach(async () => {
	await rm(root, { force: true, recursive: true });
});

test("a file is replaced whole and leaves no staging copy", async () => {
	const path = join(root, "cfg", "a.cfg");
	await writeFileAtomic(path, "one");
	await writeFileAtomic(path, "two");
	expect(await readFile(path, "utf8")).toBe("two");
	expect(await readdir(join(root, "cfg"))).toEqual(["a.cfg"]);
});

// Windows has no POSIX permission bits to keep.
test.skipIf(process.platform === "win32")("a replaced file keeps the mode of the file it replaces", async () => {
	for (const mode of [0o600, 0o751]) {
		const path = join(root, `mode-${mode.toString(8)}.cfg`);
		await writeFile(path, "one");
		await chmod(path, mode);
		await writeFileAtomic(path, "two");
		expect(await readFile(path, "utf8")).toBe("two");
		expect((await stat(path)).mode & 0o777).toBe(mode);
	}
});

test("a write that fails half way keeps the old file and leaves no staging copy", async () => {
	const path = join(root, "a.cfg");
	await writeFile(path, "kept");
	// Content the file write refuses, after the staging copy was created.
	await expect(writeFileAtomic(path, {} as unknown as string)).rejects.toThrow();
	expect(await readFile(path, "utf8")).toBe("kept");
	expect(await readdir(root)).toEqual(["a.cfg"]);
});

test("a rename that fails leaves no staging copy", async () => {
	// A folder where the file should go: the rename into place fails.
	const path = join(root, "taken");
	mkdirSync(join(path, "inside"), { recursive: true });
	await expect(writeFileAtomic(path, "new")).rejects.toThrow();
	expect(await readdir(root)).toEqual(["taken"]);
	expect(await readdir(path)).toEqual(["inside"]);
});

test("an exclusive write made twice at once creates the file once", async () => {
	const path = join(root, "mission.pop");
	const results = await Promise.allSettled([
		writeFileAtomic(path, "first", { exclusive: true }),
		writeFileAtomic(path, "second", { exclusive: true }),
	]);
	expect(results.filter((result) => result.status === "fulfilled").length).toBe(1);
	const failed = results.find((result) => result.status === "rejected") as PromiseRejectedResult;
	expect((failed.reason as NodeJS.ErrnoException).code).toBe("EEXIST");
	expect(["first", "second"]).toContain(await readFile(path, "utf8"));
	expect(await readdir(root)).toEqual(["mission.pop"]);
});

test("an exclusive write never replaces a file that is there", async () => {
	const path = join(root, "mission.pop");
	await writeFile(path, "kept");
	await expect(writeFileAtomic(path, "new", { exclusive: true })).rejects.toMatchObject({ code: "EEXIST" });
	expect(await readFile(path, "utf8")).toBe("kept");
	expect(await readdir(root)).toEqual(["mission.pop"]);
});

test("parallel changes of one file are each applied once, none lost", async () => {
	const path = join(root, "map.cfg");
	const addLine = (line: string) => (current: string | null) => `${current ?? ""}${line}\n`;
	await Promise.all(Array.from({ length: 20 }, (_, index) => updateFileAtomic(path, addLine(`line ${index}`))));
	const lines = (await readFile(path, "utf8")).trim().split("\n");
	expect(lines.length).toBe(20);
	expect(new Set(lines).size).toBe(20);
});

test("the same change sent twice (a retried call) changes the file once", async () => {
	const path = join(root, "map.cfg");
	await writeFile(path, "missions a\n");
	const setMission = (current: string | null) => (current ?? "").replace(/^missions .*$/m, "missions b");
	const first = await updateFileAtomic(path, setMission);
	const second = await updateFileAtomic(path, setMission);
	expect(first).toEqual({ after: "missions b\n", before: "missions a\n" });
	expect(second.after).toBe(second.before);
	expect(await readFile(path, "utf8")).toBe("missions b\n");
});

test("a change that throws leaves the file as it was", async () => {
	const path = join(root, "map.cfg");
	await writeFile(path, "kept\n");
	await expect(
		updateFileAtomic(path, () => {
			throw new Error("bad change");
		})
	).rejects.toThrow("bad change");
	expect(await readFile(path, "utf8")).toBe("kept\n");
	// The queue goes on after a failed job.
	await updateFileAtomic(path, (current) => `${current}more\n`);
	expect(await readFile(path, "utf8")).toBe("kept\nmore\n");
});

test("jobs of one key run one at a time, in order", async () => {
	const order: string[] = [];
	const job = (name: string, wait: number) => async () => {
		order.push(`${name} start`);
		await Bun.sleep(wait);
		order.push(`${name} end`);
	};
	await Promise.all([serialized("k", job("a", 15)), serialized("k", job("b", 1))]);
	expect(order).toEqual(["a start", "a end", "b start", "b end"]);
});

test("a folder fill that fails half way keeps the old folder", async () => {
	const folder = join(root, "cache");
	mkdirSync(folder);
	writeFileSync(join(folder, "old.txt"), "old");
	const failing = replaceFolder(folder, async (staging) => {
		await writeFile(join(staging, "half.txt"), "half");
		throw new Error("connection dropped");
	});
	await expect(failing).rejects.toThrow("connection dropped");
	expect(await readdir(folder)).toEqual(["old.txt"]);
	expect(await readdir(root)).toEqual(["cache"]);
});

test("a complete folder fill replaces the folder", async () => {
	const folder = join(root, "cache");
	mkdirSync(folder);
	writeFileSync(join(folder, "old.txt"), "old");
	await replaceFolder(folder, async (staging) => {
		await writeFile(join(staging, "new.txt"), "new");
	});
	expect(await readdir(folder)).toEqual(["new.txt"]);
	expect(await readdir(root)).toEqual(["cache"]);
});

test("two folder fills at once end with one complete folder, not a mix", async () => {
	const folder = join(root, "cache");
	const fill = (name: string) => async (staging: string) => {
		await writeFile(join(staging, `${name}.txt`), name);
		await Bun.sleep(5);
		await writeFile(join(staging, "done.txt"), name);
	};
	await Promise.all([replaceFolder(folder, fill("a")), replaceFolder(folder, fill("b"))]);
	const winner = await readFile(join(folder, "done.txt"), "utf8");
	expect((await readdir(folder)).sort()).toEqual(["done.txt", `${winner}.txt`].sort());
	expect(await readdir(root)).toEqual(["cache"]);
});
