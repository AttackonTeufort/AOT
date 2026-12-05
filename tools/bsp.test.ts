// The map reader (tools/bsp.ts) and its LZMA decoder (tools/lzma.ts), on
// synthetic maps built here, so the tests need no TF2 install. With
// AOT_TF_MAPS set to a folder of .bsp files (a server's tf/maps), every map
// in it is read too.
//
//   bun test tools/bsp.test.ts
//   AOT_TF_MAPS=/path/to/tf/maps bun test tools/bsp.test.ts

import { afterAll, beforeAll, describe, expect, test } from "bun:test";
import { mkdtemp, readdir, rm, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";

import { BSP_LUMPS, type BspModel, entityValue, parseEntities, parseVector, readBsp, readBspLump } from "./bsp";
import { decodeLzma } from "./lzma";

// ENTITY_TEXT and two models, each packed once with Python:
//   base64.b64encode(lzma.compress(data, format=lzma.FORMAT_ALONE))
// for the models, data is struct.pack('<9f3i', *mins, *maxs, *origin, 0, 0, 0)
// of both MODELS in turn. The output is 5 bytes of properties, an 8-byte size
// (all 0xff, unknown) and the raw stream, which ends with an end marker.
const ENTITY_TEXT =
	'{\n"world_maxs" "1024 1024 512"\n"classname" "worldspawn"\n"skyname" "sky_tf2_04"\n}\n' +
	[0, 1, 2, 3]
		.map((i) => `{\n"origin" "${i * 128} -${i * 64} 64"\n"TeamNum" "${2 + (i % 2)}"\n"classname" "info_player_teamspawn"\n"angles" "0 90 0"\n}\n`)
		.join("") +
	'{\n"model" "*1"\n"TeamNum" "2"\n"classname" "func_respawnroom"\n"OnStartTouch" "door,Open,,0,-1"\n"OnStartTouch" "door,Close,,5,-1"\n}\n\0';
const ENTITY_LZMA =
	"XQAAgAD//////////wA9goBGYdn2eMGT8rrZDvaPyconJVHxVUxHbvWtGb5SoU6+0XXgkunyyYqVPRmHODuexy63eqxSBM11xe6qmKnyfSy1Ky2ZuvUrdFpOqJhoHg5INQSIfzHXSQwDACHbAeeMGAKBvxzaS6h7r9J6oF/5hxMop+J1y3fewTWBLcAC71P+bGzjsn3iSacgfrZDUhdno6kwnHqXB8aVkNehH8JW4zwHa+eL7HaQXtKDO6PhWUGHO7Y6RQT3WAfSeFrbQql5CIJaJ1zKkkPFnXfB4Y0ov5r+YGlUCB2+/1pM8wA=";
const MODELS: BspModel[] = [
	{ mins: [-512, -512, -128], maxs: [512, 512, 256], origin: [0, 0, 0] },
	{ mins: [100, 200, 0], maxs: [356, 456, 128], origin: [0, 0, 0] },
];
const MODELS_LZMA = "XQAAgAD//////////wAAaC+ESPNsOkMXIVwOHnZcVzcb5aRfndqRKWrtCqfw///Q0wAA";

const encoder = new TextEncoder();

/** A FORMAT_ALONE file split into its properties and raw stream. */
function alone(base64: string): { props: Uint8Array; stream: Uint8Array } {
	const bytes = Uint8Array.from(Buffer.from(base64, "base64"));
	return { props: bytes.subarray(0, 5), stream: bytes.subarray(13) };
}

/** A lump as bspzip -repack -compress writes it: lzma_header_t, then the stream. */
function lzmaLump(base64: string, actualSize: number, cut = 0): Uint8Array {
	const { props, stream } = alone(base64);
	const kept = stream.subarray(0, stream.length - cut);
	const lump = new Uint8Array(17 + kept.length);
	const data = new DataView(lump.buffer);
	lump.set(encoder.encode("LZMA"), 0);
	data.setUint32(4, actualSize, true);
	data.setUint32(8, kept.length, true);
	lump.set(props, 12);
	lump.set(kept, 17);
	return lump;
}

function modelBytes(): Uint8Array {
	const bytes = new Uint8Array(MODELS.length * 48);
	const data = new DataView(bytes.buffer);
	MODELS.forEach((model, index) => [model.mins, model.maxs, model.origin].flat().forEach((value, i) => data.setFloat32(index * 48 + i * 4, value, true)));
	return bytes;
}

type SyntheticLump = { bytes: Uint8Array; fourCC?: number };

/** A version 20 BSP with the entity and models lumps after the header. */
function syntheticBsp(entities: SyntheticLump, models: SyntheticLump): Uint8Array {
	const header = 8 + 64 * 16 + 4;
	const file = new Uint8Array(header + entities.bytes.length + models.bytes.length);
	const data = new DataView(file.buffer);
	file.set(encoder.encode("VBSP"), 0);
	data.setInt32(4, 20, true);
	data.setInt32(header - 4, 1234, true);
	let offset = header;
	for (const [index, lump] of [
		[BSP_LUMPS.entities, entities],
		[BSP_LUMPS.models, models],
	] as const) {
		data.setInt32(8 + index * 16, offset, true);
		data.setInt32(8 + index * 16 + 4, lump.bytes.length, true);
		data.setUint32(8 + index * 16 + 12, lump.fourCC ?? 0, true);
		file.set(lump.bytes, offset);
		offset += lump.bytes.length;
	}
	return file;
}

describe("parseEntities", () => {
	test("reads entities and keeps every pair in order, duplicates included", () => {
		const entities = parseEntities(ENTITY_TEXT);
		expect(entities.map((entity) => entity.classname)).toEqual([
			"worldspawn",
			"info_player_teamspawn",
			"info_player_teamspawn",
			"info_player_teamspawn",
			"info_player_teamspawn",
			"func_respawnroom",
		]);
		expect(entities[5]?.pairs).toEqual([
			["model", "*1"],
			["TeamNum", "2"],
			["classname", "func_respawnroom"],
			["OnStartTouch", "door,Open,,0,-1"],
			["OnStartTouch", "door,Close,,5,-1"],
		]);
	});

	test("takes any character but a quote in a value, and stray white space", () => {
		const entities = parseEntities(' \r\n{"ClassName"   "logic_relay"\t"message" "a { b } \'c\'\nd"  "" ""}\n\n{ }\0\0');
		expect(entities).toEqual([
			{
				classname: "logic_relay",
				pairs: [
					["ClassName", "logic_relay"],
					["message", "a { b } 'c'\nd"],
					["", ""],
				],
			},
			{ classname: "", pairs: [] },
		]);
	});

	test("an empty lump has no entities", () => {
		expect(parseEntities("")).toEqual([]);
		expect(parseEntities("\0")).toEqual([]);
	});

	test("malformed text throws", () => {
		expect(() => parseEntities('{ "classname" }')).toThrow("has no value");
		expect(() => parseEntities('{ "classname" "a"')).toThrow("never closes");
		expect(() => parseEntities('{ "classname "a" }')).toThrow();
		expect(() => parseEntities('{ "a" "b }')).toThrow("never ends");
		expect(() => parseEntities("{ { } }")).toThrow("inside another");
		expect(() => parseEntities("}")).toThrow("never opened");
		expect(() => parseEntities('"a" "b"')).toThrow("outside an entity");
		expect(() => parseEntities("{ classname worldspawn }")).toThrow("unexpected");
	});
});

describe("entityValue", () => {
	const [entity] = parseEntities('{ "OnTrigger" "a" "classname" "trigger_once" "ontrigger" "b" }');
	test("finds the first value, keys compared without case", () => {
		expect(entity && entityValue(entity, "onTrigger")).toBe("a");
		expect(entity && entityValue(entity, "CLASSNAME")).toBe("trigger_once");
	});
	test("is undefined for a missing key", () => {
		expect(entity && entityValue(entity, "targetname")).toBeUndefined();
	});
});

describe("parseVector", () => {
	test("reads three numbers", () => {
		expect(parseVector("1 -2.5 3")).toEqual([1, -2.5, 3]);
		expect(parseVector("  .5\t+6.  1e2 ")).toEqual([0.5, 6, 100]);
	});
	test("is null for anything else", () => {
		for (const text of [undefined, "", "1 2", "1 2 3 4", "1 2 x", "1 2 NaN", "1 2 Infinity", "0x10 0 0", "1e999 0 0"]) {
			expect(parseVector(text)).toBeNull();
		}
	});
});

describe("decodeLzma", () => {
	const { props, stream } = alone(ENTITY_LZMA);
	const size = encoder.encode(ENTITY_TEXT).length;

	test("decodes a stream with an end marker", () => {
		expect(new TextDecoder().decode(decodeLzma(props, stream, size))).toBe(ENTITY_TEXT);
	});

	test("a truncated stream throws", () => {
		expect(() => decodeLzma(props, stream.subarray(0, stream.length - 20), size)).toThrow("truncated");
		expect(() => decodeLzma(props, stream.subarray(0, 3), size)).toThrow("truncated");
	});

	test("a size that does not match the stream throws", () => {
		expect(() => decodeLzma(props, stream, size - 1)).toThrow();
		expect(() => decodeLzma(props, stream, size + 1)).toThrow();
	});

	test("corrupt input and bad properties throw", () => {
		const corrupt = Uint8Array.from(stream);
		corrupt[0] = 1;
		expect(() => decodeLzma(props, corrupt, size)).toThrow("corrupt");
		const scrambled = Uint8Array.from(stream);
		for (let i = 40; i < scrambled.length; i += 7) {
			scrambled[i] = (scrambled[i] as number) ^ 0x5a;
		}
		expect(() => decodeLzma(props, scrambled, size)).toThrow();
		expect(() => decodeLzma(Uint8Array.of(225, 0, 0, 1, 0), stream, size)).toThrow("out of range");
		expect(() => decodeLzma(props.subarray(0, 4), stream, size)).toThrow("shorter than 5");
	});
});

describe("readBsp", () => {
	let dir = "";
	const entityBytes = encoder.encode(ENTITY_TEXT);
	const write = async (name: string, bytes: Uint8Array) => {
		const path = join(dir, name);
		await writeFile(path, bytes);
		return path;
	};

	beforeAll(async () => {
		dir = await mkdtemp(join(tmpdir(), "aot-bsp-"));
	});
	afterAll(async () => {
		await rm(dir, { recursive: true, force: true });
	});

	test("reads plain lumps", async () => {
		const path = await write("plain.bsp", syntheticBsp({ bytes: entityBytes }, { bytes: modelBytes() }));
		const bsp = await readBsp(path);
		expect(bsp.version).toBe(20);
		expect(bsp.mapRevision).toBe(1234);
		expect(bsp.entities).toEqual(parseEntities(ENTITY_TEXT));
		expect(bsp.models).toEqual(MODELS);
		expect(await readBspLump(path, BSP_LUMPS.entities)).toEqual({ bytes: entityBytes, compressed: false, promisedSize: entityBytes.length });
	});

	test("reads LZMA-compressed lumps", async () => {
		const models = modelBytes();
		const entities = { bytes: lzmaLump(ENTITY_LZMA, entityBytes.length), fourCC: entityBytes.length };
		const path = await write("lzma.bsp", syntheticBsp(entities, { bytes: lzmaLump(MODELS_LZMA, models.length), fourCC: models.length }));
		const bsp = await readBsp(path);
		expect(bsp.entities).toEqual(parseEntities(ENTITY_TEXT));
		expect(bsp.models).toEqual(MODELS);
		const lump = await readBspLump(path, BSP_LUMPS.entities);
		expect(lump.compressed).toBe(true);
		expect(lump.promisedSize).toBe(entityBytes.length);
		expect(lump.bytes).toEqual(entityBytes);
	});

	test("a truncated LZMA lump throws", async () => {
		const cut = await write("cut.bsp", syntheticBsp({ bytes: lzmaLump(ENTITY_LZMA, entityBytes.length, 30) }, { bytes: modelBytes() }));
		await expect(readBsp(cut)).rejects.toThrow("truncated");
		const short = lzmaLump(ENTITY_LZMA, entityBytes.length).subarray(0, 100);
		const shortPath = await write("short.bsp", syntheticBsp({ bytes: short }, { bytes: modelBytes() }));
		await expect(readBsp(shortPath)).rejects.toThrow("truncated");
	});

	test("a lump table size that differs from the LZMA header throws", async () => {
		const path = await write("size.bsp", syntheticBsp({ bytes: lzmaLump(ENTITY_LZMA, entityBytes.length), fourCC: 5 }, { bytes: modelBytes() }));
		await expect(readBsp(path)).rejects.toThrow("lump table says 5");
	});

	test("a models lump of a broken size throws", async () => {
		const path = await write("models.bsp", syntheticBsp({ bytes: entityBytes }, { bytes: modelBytes().subarray(0, 50) }));
		await expect(readBsp(path)).rejects.toThrow("whole number");
	});

	test("a file that is not a Source BSP throws", async () => {
		const text = await write("text.bsp", encoder.encode("not a map at all"));
		await expect(readBsp(text)).rejects.toThrow("is not a Source map");
		const wrong = syntheticBsp({ bytes: entityBytes }, { bytes: modelBytes() });
		wrong.set(encoder.encode("IBSP"), 0);
		await expect(readBsp(await write("quake.bsp", wrong))).rejects.toThrow("does not start with VBSP");
		const outside = syntheticBsp({ bytes: entityBytes }, { bytes: modelBytes() });
		new DataView(outside.buffer).setInt32(8 + 4, outside.length, true);
		await expect(readBsp(await write("outside.bsp", outside))).rejects.toThrow("outside the file");
	});
});

const mapsDir = process.env.AOT_TF_MAPS;

describe("the maps in AOT_TF_MAPS", () => {
	test.skipIf(!mapsDir)(
		"every map reads, has a worldspawn, and unpacks each lump to the size it promised",
		async () => {
			const dir = mapsDir as string;
			const names = (await readdir(dir)).filter((name) => name.toLowerCase().endsWith(".bsp")).sort();
			expect(names.length).toBeGreaterThan(0);
			const problems: string[] = [];
			for (const name of names) {
				const path = join(dir, name);
				try {
					const bsp = await readBsp(path);
					if (!bsp.entities.some((entity) => entity.classname === "worldspawn")) {
						problems.push(`${name}: no worldspawn`);
					}
					for (const index of Object.values(BSP_LUMPS)) {
						const lump = await readBspLump(path, index);
						if (lump.bytes.length !== lump.promisedSize) {
							problems.push(`${name}: lump ${index} is ${lump.bytes.length} bytes, promised ${lump.promisedSize}`);
						}
					}
				} catch (error) {
					problems.push((error as Error).message);
				}
			}
			expect(problems).toEqual([]);
		},
		600_000,
	);
});
