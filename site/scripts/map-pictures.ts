// Map pictures for the board: each map's wiki picture, fetched once as a
// thumbnail about WIDTH pixels wide (the original when the wiki has no such
// thumbnail) and saved as WebP in public/maps/<map>.webp. WIDTH is twice the
// widest a board card or road-crew tile shows it, so it stays sharp on
// high-density screens. Pictures shown edge to edge on a big card (the five
// ways to lose a wave) get a LARGE_WIDTH copy in public/maps/large/.

import { existsSync, readdirSync, rmSync } from "node:fs";
import { join } from "node:path";

import sharp from "sharp";

import { wikiGet } from "./wiki-api";
import { WIKI, type WikiPicture } from "./wiki-map-table";

/** The width the board's pictures are saved at. */
const WIDTH = 960;
/** The width of the large copies. */
export const LARGE_WIDTH = 1600;
const QUALITY = 72;

interface SavedPicture {
	/** Path on the site: "/maps/ctf_2fort.webp". */
	image: string;
	width: number;
	height: number;
}

function picturePath(folder: string, map: string): string {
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

/** The thumbnail of that width, or null when the wiki cannot make one. */
async function downloadThumb(picture: WikiPicture, width: number): Promise<Response | null> {
	if (picture.width <= width) {
		return null;
	}
	try {
		return await wikiGet(`${WIKI}${picture.thumb(width)}`);
	} catch (error) {
		console.warn(`${picture.file}: no ${width}px thumbnail (${error}), taking the original`);
		return null;
	}
}

/** Downloads a picture: the thumbnail of that width, or the original when
 * the picture is no wider than that or the wiki has no thumbnail for it.
 * Null when the file is gone from the wiki. */
async function download(picture: WikiPicture, width: number): Promise<Buffer | null> {
	const response =
		(await downloadThumb(picture, width)) ?? (await wikiGet(`${WIKI}${picture.original}`));
	return response ? Buffer.from(await response.arrayBuffer()) : null;
}

/**
 * Saves a map's picture under folder, unless it is there already (refresh
 * fetches it again). Returns where it is and its size; null when the wiki no
 * longer has the file. site is the folder's path on the site, width the
 * widest it is saved at.
 */
export async function savePicture(
	folder: string,
	map: string,
	picture: WikiPicture,
	refresh: boolean,
	{ site = "/maps", width: wanted = WIDTH }: { site?: string; width?: number } = {}
): Promise<SavedPicture | null> {
	const path = picturePath(folder, map);
	const image = `${site}/${map}.webp`;
	if (!refresh && existsSync(path)) {
		return { image, ...(await savedSize(path)) };
	}
	const source = await download(picture, wanted);
	if (source === null) {
		return null;
	}
	const { height, width } = await sharp(source)
		.resize({ width: wanted, withoutEnlargement: true })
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
