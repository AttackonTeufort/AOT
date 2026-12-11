// Reads files out of a Valve package (a VPK, version 1 or 2): TF2 keeps its
// own missions (scripts/population/mvm_*.pop) inside tf2_misc_dir.vpk, and
// tools/tf2-missions.ts reads them from there.
//
// A package is a _dir.vpk with the list of its files, and the data either in
// the _dir.vpk itself or in numbered archives next to it (_000.vpk, ...).

import { closeSync, openSync, readFileSync, readSync } from "node:fs";

const SIGNATURE = 0x55aa1234;
/** The archive index of a file whose data is in the _dir.vpk, after the list. */
const IN_DIR = 0x7fff;

export type VpkEntry = {
	/** The path inside the package, with / and in the case it was stored in. */
	path: string;
	archive: number;
	offset: number;
	length: number;
	/** Bytes stored in the list itself, which come before the archive's. */
	preload: Uint8Array;
};

export type Vpk = { dir: string; entries: Map<string, VpkEntry>; dataStart: number };

/** The list of a _dir.vpk: every file in it, by lower-case path. */
export function readVpk(dir: string): Vpk {
	const bytes = readFileSync(dir);
	const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
	if (view.getUint32(0, true) !== SIGNATURE) {
		throw new Error(`${dir} is not a VPK`);
	}
	const version = view.getUint32(4, true);
	if (version !== 1 && version !== 2) {
		throw new Error(`${dir} is VPK version ${version}; only 1 and 2 are read`);
	}
	const treeSize = view.getUint32(8, true);
	const headerSize = version === 2 ? 28 : 12;
	let at = headerSize;
	const text = () => {
		const end = bytes.indexOf(0, at);
		const value = new TextDecoder().decode(bytes.subarray(at, end));
		at = end + 1;
		return value;
	};
	const entries = new Map<string, VpkEntry>();
	for (let ext = text(); ext !== ""; ext = text()) {
		for (let folder = text(); folder !== ""; folder = text()) {
			for (let name = text(); name !== ""; name = text()) {
				const preloadSize = view.getUint16(at + 4, true);
				const archive = view.getUint16(at + 6, true);
				const offset = view.getUint32(at + 8, true);
				const length = view.getUint32(at + 12, true);
				at += 18;
				const preload = bytes.subarray(at, at + preloadSize);
				at += preloadSize;
				// A single space stands for "none": a file at the root, or with no extension.
				const path = `${folder === " " ? "" : `${folder}/`}${name}${ext === " " ? "" : `.${ext}`}`;
				entries.set(path.toLowerCase(), { archive, length, offset, path, preload });
			}
		}
	}
	return { dataStart: headerSize + treeSize, dir, entries };
}

/** A file's bytes. */
export function readVpkFile(vpk: Vpk, entry: VpkEntry): Uint8Array {
	const out = new Uint8Array(entry.preload.length + entry.length);
	out.set(entry.preload, 0);
	if (entry.length > 0) {
		const inDir = entry.archive === IN_DIR;
		const archive = inDir ? vpk.dir : vpk.dir.replace(/_dir\.vpk$/i, `_${String(entry.archive).padStart(3, "0")}.vpk`);
		const fd = openSync(archive, "r");
		try {
			readSync(fd, out, entry.preload.length, entry.length, (inDir ? vpk.dataStart : 0) + entry.offset);
		} finally {
			closeSync(fd);
		}
	}
	return out;
}
