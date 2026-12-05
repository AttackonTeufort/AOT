// Map pictures for the board: each map's wiki picture, fetched once as a
// thumbnail about WIDTH pixels wide (the original when the wiki has no such
// thumbnail) and saved as WebP in public/maps/<map>.webp.

import { existsSync, readdirSync, rmSync } from "node:fs";
import { join } from "node:path";

import sharp from "sharp";

import { wikiGet } from "./wiki-api";
import { WIKI, type WikiPicture } from "./wiki-map-table";

/** The width the board's pictures are saved at. */
export const WIDTH = 480;
const QUALITY = 72;

export interface SavedPicture {
	/** Path on the site: "/maps/ctf_2fort.webp". */
	image: string;
	width: number;
	height: number;
}

export function picturePath(folder: string, map: string): string {
	return join(folder, `${map}.webp`);
}

/** The size of a picture already saved. */
async function savedSize(path: string): Promise<{ width: number; height: number }> {
	const { height, width } = await sharp(path).metadata();
	if (!width || !height) {
		throw new Error(`${path}: not a picture`);
	}
	return { height, width };
}

/** The WIDTH thumbnail, or null when the wiki cannot make one. */
async function downloadThumb(picture: WikiPicture): Promise<Response | null> {
	if (picture.width <= WIDTH) {
		return null;
	}
	try {
		return await wikiGet(`${WIKI}${picture.thumb(WIDTH)}`);
	} catch (error) {
		console.warn(`${picture.file}: no ${WIDTH}px thumbnail (${error}), taking the original`);
		return null;
	}
}

/** Downloads a picture: the WIDTH thumbnail, or the original when the
 * picture is no wider than that or the wiki has no thumbnail for it. Null
 * when the file is gone from the wiki. */
async function download(picture: WikiPicture): Promise<Buffer | null> {
	const response = (await downloadThumb(picture)) ?? (await wikiGet(`${WIKI}${picture.original}`));
	return response ? Buffer.from(await response.arrayBuffer()) : null;
}

/**
 * Saves a map's picture under folder, unless it is there already (refresh
 * fetches it again). Returns where it is and its size; null when the wiki no
 * longer has the file.
 */
export async function savePicture(
	folder: string,
	map: string,
	picture: WikiPicture,
	refresh: boolean
): Promise<SavedPicture | null> {
	const path = picturePath(folder, map);
	const image = `/maps/${map}.webp`;
	if (!refresh && existsSync(path)) {
		return { image, ...(await savedSize(path)) };
	}
	const source = await download(picture);
	if (source === null) {
		return null;
	}
	const { height, width } = await sharp(source)
		.resize({ width: WIDTH, withoutEnlargement: true })
		.webp({ quality: QUALITY })
		.toFile(path);
	return { height, image, width };
}

/** Deletes pictures of maps no longer listed; returns their file names. */
export function removeStalePictures(folder: string, maps: ReadonlySet<string>): string[] {
	const stale = readdirSync(folder).filter(
		(file) => file.endsWith(".webp") && !maps.has(file.slice(0, -".webp".length))
	);
	for (const file of stale) {
		rmSync(join(folder, file));
	}
	return stale;
}
