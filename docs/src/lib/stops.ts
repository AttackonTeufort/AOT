import { source } from "./source";

/**
 * Every docs page in sidebar order, with the group it sits under
 * (the "---Group---" lines of content/docs/meta.json). The page header takes
 * its sticker and photo from the group; the footer takes the pages either side.
 */
export type Stop = {
	description?: string;
	group: string;
	/** 0-based place of the group in the sidebar. */
	groupIndex: number;
	title: string;
	url: string;
};

export function listStops(): Stop[] {
	const stops: Stop[] = [];
	let group = "";
	let groupIndex = -1;

	for (const node of source.getPageTree().children) {
		if (node.type === "separator") {
			group = typeof node.name === "string" ? node.name : "";
			groupIndex += 1;
			continue;
		}
		if (node.type !== "page") {
			continue;
		}
		const page = source.getPages().find((entry) => entry.url === node.url);
		stops.push({
			description: page?.data.description,
			group,
			groupIndex: Math.max(groupIndex, 0),
			title: page?.data.title ?? (typeof node.name === "string" ? node.name : ""),
			url: node.url,
		});
	}

	return stops;
}

/** One photo from the tour per group, so each part of the docs has its own place. */
export const GROUP_PHOTOS = ["upward", "badlands", "viaduct", "foundry"] as const;
export const HOME_PHOTO = "2fort";
