// Reads the map tables on the Team Fortress Wiki's "List of maps" page, as the
// MediaWiki API renders it (action=parse, prop=text). Each table row is: the
// map's picture (an <img> in a link to the map's page), its name (italic for
// a community map), its game modes, <code>file name</code>, the date added
// (a hidden span holding an ISO date) and its developers.

export const WIKI = "https://wiki.teamfortress.com";

/** A picture on the wiki, with the paths to its original and a thumbnail. */
export interface WikiPicture {
	/** The file's name on the wiki, as it appears in its URL: "Ctf_2fort_bridge_ss.png". */
	file: string;
	/** The original file, under /w/images. */
	original: string;
	/** The thumbnail of a given width, under /w/images/thumb. */
	thumb: (width: number) => string;
	/** The original's size, from data-file-width and data-file-height. */
	width: number;
	height: number;
}

/** One row of a map table. */
export interface WikiMapRow {
	/** File name: "ctf_2fort". */
	map: string;
	/** The name as the wiki shows it: "Badlands (Control Point)". */
	title: string;
	/** The map's page, a path on the wiki: "/wiki/2Fort". */
	page: string;
	modes: string[];
	/** ISO date, or null when the row has none. */
	added: string | null;
	community: boolean;
	picture: WikiPicture | null;
}

const ENTITIES: Record<string, string> = {
	amp: "&",
	apos: "'",
	gt: ">",
	lt: "<",
	nbsp: " ",
	quot: '"',
};

/** Decodes the HTML entities MediaWiki writes in text. */
export function decodeEntities(text: string): string {
	return text.replace(/&(#x[0-9a-f]+|#\d+|[a-z]+);/gi, (whole, name: string) => {
		if (name[0] === "#") {
			const code = name[1] === "x" || name[1] === "X"
				? Number.parseInt(name.slice(2), 16)
				: Number.parseInt(name.slice(1), 10);
			return code === 160 ? " " : String.fromCodePoint(code);
		}
		return ENTITIES[name.toLowerCase()] ?? whole;
	});
}

/** A cell's text: tags dropped, entities decoded, spaces folded. */
function cellText(html: string): string {
	return decodeEntities(html.replace(/<[^>]+>/g, " ")).replace(/\s+/g, " ").trim();
}

function attribute(tag: string, name: string): string | null {
	const match = tag.match(new RegExp(`\\s${name}="([^"]*)"`));
	return match?.[1] === undefined ? null : decodeEntities(match[1]);
}

/** The picture an <img> shows, from its src: a thumbnail
 * (/w/images/thumb/a/ab/File/150px-File) or the original (/w/images/a/ab/File). */
export function readPicture(img: string): WikiPicture | null {
	const src = attribute(img, "src");
	const width = Number(attribute(img, "data-file-width"));
	const height = Number(attribute(img, "data-file-height"));
	const match = src?.match(
		/^\/w\/images\/(?:thumb\/)?([0-9a-f])\/([0-9a-f]{2})\/([^/]+)(?:\/[^/]+)?$/
	);
	if (!match || !(width > 0) || !(height > 0)) {
		return null;
	}
	const [, a, ab, file] = match as unknown as [string, string, string, string];
	// MediaWiki renders SVG thumbnails as PNG.
	const tail = /\.svg$/i.test(file) ? ".png" : "";
	return {
		file,
		height,
		original: `/w/images/${a}/${ab}/${file}`,
		thumb: (size) => `/w/images/thumb/${a}/${ab}/${file}/${size}px-${file}${tail}`,
		width,
	};
}

/** The first wikitable after the heading with this id, or null. */
function tableAfter(html: string, sectionId: string): string | null {
	const heading = html.indexOf(`id="${sectionId}"`);
	if (heading < 0) {
		return null;
	}
	const start = html.indexOf('<table class="wikitable', heading);
	const end = html.indexOf("</table>", start);
	if (start < 0 || end < 0) {
		return null;
	}
	return html.slice(start, end);
}

function readRow(row: string): WikiMapRow | null {
	const cells = row.split(/<td[^>]*>/).slice(1);
	const [pictureCell = "", nameCell = "", modeCell = "", fileCell = "", dateCell = ""] = cells;
	const map = fileCell.match(/<code>([^<]+)<\/code>/)?.[1]?.trim();
	if (!map || cells.length < 5) {
		return null;
	}
	const link = nameCell.match(/<a [^>]*>/)?.[0] ?? pictureCell.match(/<a [^>]*>/)?.[0] ?? "";
	const img = pictureCell.match(/<img [^>]*>/)?.[0];
	return {
		added: dateCell.match(/display:\s*none[^>]*>(\d{4}-\d{2}-\d{2})</)?.[1] ?? null,
		community: /^<i>/.test(nameCell.trim()),
		map: decodeEntities(map),
		modes: modeCell
			.split(/<br\s*\/?>/)
			.map(cellText)
			.filter((mode) => mode !== "" && mode !== "N/A"),
		page: attribute(link, "href") ?? `/wiki/${encodeURIComponent(map)}`,
		picture: img ? readPicture(img) : null,
		title: cellText(nameCell),
	};
}

/** Every row of the map table under a heading ("Maps", "Developer_maps"). */
export function readMapTable(html: string, sectionId: string): WikiMapRow[] {
	const table = tableAfter(html, sectionId);
	if (table === null) {
		throw new Error(`the list of maps has no table under #${sectionId}`);
	}
	return table.split(/<tr[^>]*>/).flatMap((row) => {
		const read = readRow(row);
		return read ? [read] : [];
	});
}
