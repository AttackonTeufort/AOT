// A reader for Source engine maps (.bsp): the entity lump and the brush models'
// bounds, so a tool can see a TF2 map's spawn rooms, control points, flags and
// payload track without running the game. Used by the tools that add maps and
// missions to AOT. It reads only the header and the two lumps it needs, so a
// 100 MB map costs a few hundred KB, and opens lumps that bspzip -repack
// -compress packed with LZMA (tools/lzma.ts).
//
// The lump table is read the way TF2 and most Source games lay it out
// (fileofs, filelen, version, fourCC). Left 4 Dead 2 orders it differently and
// is not read.

import { open } from "node:fs/promises";

import { decodeLzma } from "./lzma";

/** One entity of the map's entity lump. pairs keeps every key in file order, duplicates included (outputs repeat keys). */
export type BspEntity = { classname: string; pairs: [string, string][] };
/** A brush model's bounds (model 0 is the world; a brush entity names its model as "*<index>"). */
export type BspModel = { mins: [number, number, number]; maxs: [number, number, number]; origin: [number, number, number] };
export type BspFile = { version: number; mapRevision: number; entities: BspEntity[]; models: BspModel[] };

/** The lumps this reader knows: lump 0 holds the entities, lump 14 the brush models (dmodel_t). */
export const BSP_LUMPS = { entities: 0, models: 14 } as const;

/** One lump's bytes, unpacked. */
export type BspLump = {
	bytes: Uint8Array;
	/** The lump was LZMA-compressed in the file. */
	compressed: boolean;
	/** The size the file promised: filelen for a plain lump, the LZMA header's actualSize for a compressed one. */
	promisedSize: number;
};

const LUMP_COUNT = 64;
const LUMP_SIZE = 16;
const HEADER_SIZE = 8 + LUMP_COUNT * LUMP_SIZE + 4;
const LZMA_HEADER_SIZE = 17;
const MODEL_SIZE = 48;

type LumpEntry = { offset: number; length: number; fourCC: number };
type Header = { version: number; mapRevision: number; lumps: LumpEntry[] };
type FileHandle = Awaited<ReturnType<typeof open>>;

const view = (bytes: Uint8Array) => new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
const ascii = (bytes: Uint8Array, start: number) => String.fromCharCode(...bytes.subarray(start, start + 4));

/** length bytes of the file at offset; throws when the file ends first. */
async function readAt(handle: FileHandle, offset: number, length: number, what: string): Promise<Uint8Array> {
	const bytes = new Uint8Array(length);
	let done = 0;
	while (done < length) {
		const { bytesRead } = await handle.read(bytes, done, length - done, offset + done);
		if (bytesRead === 0) {
			throw new Error(`${what} runs past the end of the file`);
		}
		done += bytesRead;
	}
	return bytes;
}

async function readHeader(handle: FileHandle, path: string): Promise<Header> {
	const size = (await handle.stat()).size;
	if (size < HEADER_SIZE) {
		throw new Error(`${path} is not a Source map (.bsp): it is too short for a BSP header`);
	}
	const bytes = await readAt(handle, 0, HEADER_SIZE, "the header");
	if (ascii(bytes, 0) !== "VBSP") {
		throw new Error(`${path} is not a Source map (.bsp): it does not start with VBSP`);
	}
	const data = view(bytes);
	const lumps: LumpEntry[] = [];
	for (let i = 0; i < LUMP_COUNT; i++) {
		const at = 8 + i * LUMP_SIZE;
		const offset = data.getInt32(at, true);
		const length = data.getInt32(at + 4, true);
		if (offset < 0 || length < 0 || offset + length > size) {
			throw new Error(`${path} is corrupt: lump ${i} (offset ${offset}, length ${length}) is outside the file`);
		}
		lumps.push({ offset, length, fourCC: data.getUint32(at + 12, true) });
	}
	return { version: data.getInt32(4, true), mapRevision: data.getInt32(HEADER_SIZE - 4, true), lumps };
}

/** A lump's bytes, unpacked when they start with an LZMA header. */
function unpackLump(raw: Uint8Array, entry: LumpEntry, index: number): BspLump {
	if (raw.length < LZMA_HEADER_SIZE || ascii(raw, 0) !== "LZMA") {
		return { bytes: raw, compressed: false, promisedSize: raw.length };
	}
	const data = view(raw);
	const actualSize = data.getUint32(4, true);
	const lzmaSize = data.getUint32(8, true);
	if (entry.fourCC !== 0 && entry.fourCC !== actualSize) {
		throw new Error(`lump ${index} is corrupt: the lump table says ${entry.fourCC} bytes, its LZMA header ${actualSize}`);
	}
	if (LZMA_HEADER_SIZE + lzmaSize > raw.length) {
		throw new Error(`lump ${index} is truncated: its LZMA header says ${lzmaSize} bytes, the lump holds ${raw.length - LZMA_HEADER_SIZE}`);
	}
	const props = raw.subarray(12, LZMA_HEADER_SIZE);
	const stream = raw.subarray(LZMA_HEADER_SIZE, LZMA_HEADER_SIZE + lzmaSize);
	try {
		return { bytes: decodeLzma(props, stream, actualSize), compressed: true, promisedSize: actualSize };
	} catch (error) {
		throw new Error(`lump ${index}: ${(error as Error).message}`);
	}
}

async function readLumpOf(handle: FileHandle, header: Header, index: number): Promise<BspLump> {
	const entry = header.lumps[index];
	if (entry === undefined) {
		throw new Error(`a BSP has no lump ${index}`);
	}
	const raw = await readAt(handle, entry.offset, entry.length, `lump ${index}`);
	return unpackLump(raw, entry, index);
}

/** Opens a .bsp, reads its header and hands both to read. */
async function withBsp<T>(path: string, read: (handle: FileHandle, header: Header) => Promise<T>): Promise<T> {
	const handle = await open(path, "r");
	try {
		return await read(handle, await readHeader(handle, path));
	} catch (error) {
		const message = (error as Error).message;
		throw new Error(message.startsWith(path) ? message : `${path}: ${message}`);
	} finally {
		await handle.close();
	}
}

/** One lump of a .bsp (index 0 to 63), unpacked; BSP_LUMPS names the ones this reader parses. */
export async function readBspLump(path: string, index: number): Promise<BspLump> {
	return withBsp(path, (handle, header) => readLumpOf(handle, header, index));
}

/** The dmodel_t array of the models lump. */
function parseModels(bytes: Uint8Array): BspModel[] {
	if (bytes.length % MODEL_SIZE !== 0) {
		throw new Error(`the models lump is ${bytes.length} bytes, not a whole number of ${MODEL_SIZE}-byte models`);
	}
	const data = view(bytes);
	const vector = (at: number): [number, number, number] => [
		data.getFloat32(at, true),
		data.getFloat32(at + 4, true),
		data.getFloat32(at + 8, true),
	];
	const models: BspModel[] = [];
	for (let at = 0; at < bytes.length; at += MODEL_SIZE) {
		models.push({ mins: vector(at), maxs: vector(at + 12), origin: vector(at + 24) });
	}
	return models;
}

/** Reads a .bsp file. Throws an Error with a plain message when the file is not a Source BSP. */
export async function readBsp(path: string): Promise<BspFile> {
	return withBsp(path, async (handle, header) => {
		const entities = await readLumpOf(handle, header, BSP_LUMPS.entities);
		const models = await readLumpOf(handle, header, BSP_LUMPS.models);
		const text = new TextDecoder("utf-8").decode(entities.bytes);
		return {
			version: header.version,
			mapRevision: header.mapRevision,
			entities: parseEntities(text),
			models: parseModels(models.bytes),
		};
	});
}

const isSpace = (char: string) => char === " " || char === "\t" || char === "\r" || char === "\n" || char === "\v" || char === "\f";

/** Parses entity lump text ("{ "key" "value" ... } { ... }"). */
export function parseEntities(text: string): BspEntity[] {
	const entities: BspEntity[] = [];
	let pairs: [string, string][] | null = null;
	let key: string | null = null;
	let at = 0;
	const fail = (why: string) => new Error(`the entity lump is malformed at character ${at}: ${why}`);
	while (at < text.length) {
		const char = text[at] as string;
		if (char === "\0") {
			break;
		}
		if (isSpace(char)) {
			at++;
		} else if (char === "{") {
			if (pairs !== null) {
				throw fail("an entity opens inside another");
			}
			pairs = [];
			at++;
		} else if (char === "}") {
			if (pairs === null) {
				throw fail("an entity closes that never opened");
			}
			if (key !== null) {
				throw fail(`key "${key}" has no value`);
			}
			const entity: BspEntity = { classname: "", pairs };
			entity.classname = entityValue(entity, "classname") ?? "";
			entities.push(entity);
			pairs = null;
			at++;
		} else if (char === '"') {
			if (pairs === null) {
				throw fail("a quoted string outside an entity");
			}
			const end = text.indexOf('"', at + 1);
			if (end < 0) {
				throw fail("a quoted string never ends");
			}
			const word = text.slice(at + 1, end);
			if (key === null) {
				key = word;
			} else {
				pairs.push([key, word]);
				key = null;
			}
			at = end + 1;
		} else {
			throw fail(`unexpected ${JSON.stringify(char)}`);
		}
	}
	if (pairs !== null) {
		throw fail("the last entity never closes");
	}
	return entities;
}

/** An entity's first value for a key, keys compared without case; undefined when it has none. */
export function entityValue(entity: BspEntity, key: string): string | undefined {
	const wanted = key.toLowerCase();
	return entity.pairs.find(([name]) => name.toLowerCase() === wanted)?.[1];
}

const NUMBER = /^[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?$/;

/** "x y z" as three numbers; null when the text is not three finite numbers. */
export function parseVector(text: string | undefined): [number, number, number] | null {
	if (text === undefined) {
		return null;
	}
	const parts = text.trim().split(/\s+/);
	if (parts.length !== 3 || !parts.every((part) => NUMBER.test(part))) {
		return null;
	}
	const [x, y, z] = parts.map(Number) as [number, number, number];
	return Number.isFinite(x) && Number.isFinite(y) && Number.isFinite(z) ? [x, y, z] : null;
}
