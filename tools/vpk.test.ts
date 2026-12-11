// The VPK reader (tools/vpk.ts) on a small package written here: one file
// whose first bytes are in the list and the rest after it, as TF2 stores many.
//
//   bun test tools

import { afterAll, expect, test } from "bun:test";
import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

import { readVpk, readVpkFile } from "./vpk";

const folder = mkdtempSync(join(tmpdir(), "vpk-"));
afterAll(() => rmSync(folder, { force: true, recursive: true }));

function writePackage(path: string, body: string) {
	const content = Buffer.from(body);
	const preload = content.subarray(0, 4);
	const rest = content.subarray(4);
	const entry = Buffer.alloc(18);
	entry.writeUInt32LE(0, 0);
	entry.writeUInt16LE(preload.length, 4);
	entry.writeUInt16LE(0x7fff, 6);
	entry.writeUInt32LE(0, 8);
	entry.writeUInt32LE(rest.length, 12);
	entry.writeUInt16LE(0xffff, 16);
	const tree = Buffer.concat([Buffer.from("pop\0scripts/population\0mvm_test\0"), entry, preload, Buffer.from("\0\0\0")]);
	const header = Buffer.alloc(28);
	header.writeUInt32LE(0x55aa1234, 0);
	header.writeUInt32LE(2, 4);
	header.writeUInt32LE(tree.length, 8);
	header.writeUInt32LE(rest.length, 12);
	writeFileSync(path, Buffer.concat([header, tree, rest]));
}

test("reads a file's path and bytes from a version 2 package", () => {
	const path = join(folder, "test_dir.vpk");
	writePackage(path, "WaveSchedule { }");
	const vpk = readVpk(path);
	expect([...vpk.entries.keys()]).toEqual(["scripts/population/mvm_test.pop"]);
	const entry = vpk.entries.get("scripts/population/mvm_test.pop");
	expect(entry).toBeDefined();
	expect(Buffer.from(readVpkFile(vpk, entry as NonNullable<typeof entry>)).toString()).toBe("WaveSchedule { }");
});

test("refuses a file that is not a package", () => {
	const path = join(folder, "not_dir.vpk");
	writeFileSync(path, Buffer.alloc(32));
	expect(() => readVpk(path)).toThrow("not a VPK");
});
