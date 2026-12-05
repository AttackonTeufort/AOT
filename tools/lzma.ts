// A decoder for raw LZMA1 streams, written after the reference decoder of the
// LZMA specification (LzmaSpec.cpp in the LZMA SDK). Bun has no LZMA and the
// tools take no dependencies, so the map reader (tools/bsp.ts) uses this to
// open the lumps that bspzip -repack -compress packed.
//
// The output is exactly the size the caller names. A stream may end there
// without an end marker (Source maps do) or carry one (xz and Python write
// one). Corrupt or truncated input throws instead of giving wrong bytes.

const PROB_BITS = 11;
const PROB_INIT = 1 << (PROB_BITS - 1);
const MOVE_BITS = 5;
const TOP = 2 ** 24;
const STATES = 12;
const POS_STATES_MAX = 16;
const END_POS_MODEL = 14;
const FULL_DISTANCES = 128;
const ALIGN_BITS = 4;
const LEN_STATES = 4;
const MATCH_MIN_LEN = 2;
const END_MARKER = 0xffffffff;
const DICT_MIN = 4096;

const probs = (count: number) => new Uint16Array(count).fill(PROB_INIT);

/** The arithmetic decoder every bit of the stream goes through. */
class RangeDecoder {
	private range = 0xffffffff;
	private code = 0;
	private pos = 0;

	constructor(private readonly data: Uint8Array) {
		if (this.next() !== 0) {
			throw new Error("LZMA stream is corrupt: its first byte is not 0");
		}
		for (let i = 0; i < 4; i++) {
			this.code = (this.code * 256 + this.next()) >>> 0;
		}
		if (this.code === this.range) {
			throw new Error("LZMA stream is corrupt: bad range coder start");
		}
	}

	/** The stream ended cleanly: the encoder flushed with a code of 0. */
	get finishedOk(): boolean {
		return this.code === 0;
	}

	private next(): number {
		const byte = this.data[this.pos++];
		if (byte === undefined) {
			throw new Error("LZMA stream is truncated");
		}
		return byte;
	}

	private normalize(): void {
		if (this.range < TOP) {
			this.range = (this.range * 256) >>> 0;
			this.code = (this.code * 256 + this.next()) >>> 0;
		}
	}

	/** count bits of equal chance, high bit first. */
	directBits(count: number): number {
		let result = 0;
		for (let i = 0; i < count; i++) {
			this.range >>>= 1;
			this.code = (this.code - this.range) >>> 0;
			const t = 0 - (this.code >>> 31);
			this.code = (this.code + (this.range & t)) >>> 0;
			if (this.code === this.range) {
				throw new Error("LZMA stream is corrupt: bad direct bits");
			}
			this.normalize();
			result = result * 2 + (t + 1);
		}
		return result;
	}

	/** One bit coded with the probability at probs[index], which it then updates. */
	bit(table: Uint16Array, index: number): number {
		const prob = table[index] as number;
		const bound = (this.range >>> PROB_BITS) * prob;
		let result: number;
		if (this.code < bound) {
			table[index] = prob + (((1 << PROB_BITS) - prob) >>> MOVE_BITS);
			this.range = bound;
			result = 0;
		} else {
			table[index] = prob - (prob >>> MOVE_BITS);
			this.code -= bound;
			this.range -= bound;
			result = 1;
		}
		this.normalize();
		return result;
	}

	/** bits bits through a tree of probabilities starting at offset, high bit first. */
	tree(table: Uint16Array, bits: number, offset = 0): number {
		let m = 1;
		for (let i = 0; i < bits; i++) {
			m = (m << 1) + this.bit(table, offset + m);
		}
		return m - (1 << bits);
	}

	/** bits bits through a tree of probabilities starting at offset, low bit first. */
	reverseTree(table: Uint16Array, bits: number, offset = 0): number {
		let m = 1;
		let symbol = 0;
		for (let i = 0; i < bits; i++) {
			const bit = this.bit(table, offset + m);
			m = (m << 1) + bit;
			symbol |= bit << i;
		}
		return symbol;
	}
}

/** The length coder of matches and of rep matches: 0 to 271, before MATCH_MIN_LEN. */
class LengthDecoder {
	private readonly choice = probs(2);
	private readonly low = probs(POS_STATES_MAX << 3);
	private readonly mid = probs(POS_STATES_MAX << 3);
	private readonly high = probs(1 << 8);

	decode(rc: RangeDecoder, posState: number): number {
		if (rc.bit(this.choice, 0) === 0) {
			return rc.tree(this.low, 3, posState << 3);
		}
		if (rc.bit(this.choice, 1) === 0) {
			return 8 + rc.tree(this.mid, 3, posState << 3);
		}
		return 16 + rc.tree(this.high, 8);
	}
}

/** lc, lp, pb and the dictionary size from the 5-byte properties header. */
function readProps(props: Uint8Array): { lc: number; lp: number; pb: number; dictSize: number } {
	if (props.length < 5) {
		throw new Error("LZMA properties are shorter than 5 bytes");
	}
	let d = props[0] as number;
	if (d >= 9 * 5 * 5) {
		throw new Error(`LZMA properties byte ${d} is out of range`);
	}
	const lc = d % 9;
	d = Math.floor(d / 9);
	const lp = d % 5;
	const pb = Math.floor(d / 5);
	const size = new DataView(props.buffer, props.byteOffset, props.byteLength).getUint32(1, true);
	return { lc, lp, pb, dictSize: Math.max(size, DICT_MIN) };
}

/** The decoder's state: its probabilities, its output and the last four distances. */
class Decoder {
	private readonly out: Uint8Array;
	private pos = 0;
	private state = 0;
	private readonly reps = [0, 0, 0, 0];
	private readonly literals: Uint16Array;
	private readonly isMatch = probs(STATES << 4);
	private readonly isRep = probs(STATES);
	private readonly isRepG0 = probs(STATES);
	private readonly isRepG1 = probs(STATES);
	private readonly isRepG2 = probs(STATES);
	private readonly isRep0Long = probs(STATES << 4);
	private readonly posSlot = probs(LEN_STATES << 6);
	private readonly posCoders = probs(1 + FULL_DISTANCES - END_POS_MODEL);
	private readonly align = probs(1 << ALIGN_BITS);
	private readonly lengths = new LengthDecoder();
	private readonly repLengths = new LengthDecoder();

	constructor(
		private readonly rc: RangeDecoder,
		private readonly lc: number,
		private readonly lp: number,
		private readonly pb: number,
		private readonly dictSize: number,
		size: number,
	) {
		this.out = new Uint8Array(size);
		this.literals = probs(0x300 << (lc + lp));
	}

	/** The byte dist bytes back from the end of the output (dist 1 is the last). */
	private byteBack(dist: number): number {
		return this.out[this.pos - dist] as number;
	}

	private literal(): void {
		const prev = this.pos > 0 ? this.byteBack(1) : 0;
		const litState = ((this.pos & ((1 << this.lp) - 1)) << this.lc) + (prev >>> (8 - this.lc));
		const base = 0x300 * litState;
		let symbol = 1;
		if (this.state >= 7) {
			let matchByte = this.byteBack((this.reps[0] as number) + 1);
			do {
				const matchBit = (matchByte >>> 7) & 1;
				matchByte <<= 1;
				const bit = this.rc.bit(this.literals, base + ((1 + matchBit) << 8) + symbol);
				symbol = (symbol << 1) | bit;
				if (matchBit !== bit) {
					break;
				}
			} while (symbol < 0x100);
		}
		while (symbol < 0x100) {
			symbol = (symbol << 1) | this.rc.bit(this.literals, base + symbol);
		}
		this.out[this.pos++] = symbol - 0x100;
		this.state = this.state < 4 ? 0 : this.state < 10 ? this.state - 3 : this.state - 6;
	}

	/** A match's distance less one; END_MARKER for the end marker. */
	private distance(len: number): number {
		const lenState = Math.min(len, LEN_STATES - 1);
		const slot = this.rc.tree(this.posSlot, 6, lenState << 6);
		if (slot < 4) {
			return slot;
		}
		const directBits = (slot >>> 1) - 1;
		let dist = (2 | (slot & 1)) * 2 ** directBits;
		if (slot < END_POS_MODEL) {
			return dist + this.rc.reverseTree(this.posCoders, directBits, dist - slot);
		}
		dist += this.rc.directBits(directBits - ALIGN_BITS) * 2 ** ALIGN_BITS;
		return dist + this.rc.reverseTree(this.align, ALIGN_BITS);
	}

	private copyMatch(len: number): void {
		const dist = (this.reps[0] as number) + 1;
		for (let i = 0; i < len; i++) {
			this.out[this.pos] = this.out[this.pos - dist] as number;
			this.pos++;
		}
	}

	/** A rep match: one of the last four distances again, or the one-byte short rep. Returns its length, or null after a short rep. */
	private repMatch(posState: number): number | null {
		const { rc, reps, state } = this;
		if (this.pos === 0) {
			throw new Error("LZMA stream is corrupt: a rep match before any output");
		}
		if (rc.bit(this.isRepG0, state) === 0) {
			if (rc.bit(this.isRep0Long, (state << 4) + posState) === 0) {
				this.state = state < 7 ? 9 : 11;
				this.out[this.pos] = this.byteBack((reps[0] as number) + 1);
				this.pos++;
				return null;
			}
		} else {
			let dist: number;
			if (rc.bit(this.isRepG1, state) === 0) {
				dist = reps[1] as number;
			} else {
				if (rc.bit(this.isRepG2, state) === 0) {
					dist = reps[2] as number;
				} else {
					dist = reps[3] as number;
					reps[3] = reps[2] as number;
				}
				reps[2] = reps[1] as number;
			}
			reps[1] = reps[0] as number;
			reps[0] = dist;
		}
		this.state = state < 7 ? 8 : 11;
		return this.repLengths.decode(rc, posState);
	}

	/** Decodes until the output is full (and the stream ends) or the end marker. */
	run(): Uint8Array {
		const { rc, out, reps } = this;
		for (;;) {
			const left = out.length - this.pos;
			if (left === 0 && rc.finishedOk) {
				return out;
			}
			const posState = this.pos & ((1 << this.pb) - 1);
			if (rc.bit(this.isMatch, (this.state << 4) + posState) === 0) {
				if (left === 0) {
					throw new Error("LZMA stream has more data than its size");
				}
				this.literal();
				continue;
			}
			let len: number;
			if (rc.bit(this.isRep, this.state) !== 0) {
				if (left === 0) {
					throw new Error("LZMA stream has more data than its size");
				}
				const repLen = this.repMatch(posState);
				if (repLen === null) {
					continue;
				}
				len = repLen;
			} else {
				reps[3] = reps[2] as number;
				reps[2] = reps[1] as number;
				reps[1] = reps[0] as number;
				len = this.lengths.decode(rc, posState);
				this.state = this.state < 7 ? 7 : 10;
				reps[0] = this.distance(len);
				if (reps[0] === END_MARKER) {
					if (left !== 0) {
						throw new Error(`LZMA stream ended ${left} bytes short of its size`);
					}
					if (!rc.finishedOk) {
						throw new Error("LZMA stream is corrupt after its end marker");
					}
					return out;
				}
				if (left === 0) {
					throw new Error("LZMA stream has more data than its size");
				}
				if (reps[0] >= this.dictSize || reps[0] >= this.pos) {
					throw new Error("LZMA stream is corrupt: a match reaches back past the start");
				}
			}
			len += MATCH_MIN_LEN;
			if (len > left) {
				throw new Error("LZMA stream has more data than its size");
			}
			this.copyMatch(len);
		}
	}
}

/** Decodes a raw LZMA1 stream. props is the 5-byte properties header (lc/lp/pb byte + 4-byte little-endian dictionary size). */
export function decodeLzma(props: Uint8Array, data: Uint8Array, uncompressedSize: number): Uint8Array {
	if (!Number.isSafeInteger(uncompressedSize) || uncompressedSize < 0) {
		throw new Error(`LZMA size ${uncompressedSize} is not a size`);
	}
	const { lc, lp, pb, dictSize } = readProps(props);
	return new Decoder(new RangeDecoder(data), lc, lp, pb, dictSize, uncompressedSize).run();
}
