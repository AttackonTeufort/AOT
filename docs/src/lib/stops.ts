import { source } from "./source";

/**
 * Every docs page in sidebar order, with the group it sits under: the
 * "---Group---" lines of content/docs/meta.json, or a folder at the top of
 * the sidebar ("For developers"), whose pages, and the folders in it, all
 * count as that one group. The page header takes its sticker and photo from
 * the group; the footer takes the pages either side.
 */
export type Stop = {
	description?: string;
	group: string;
	/** 0-based place of the group in the sidebar. */
	groupIndex: number;
	title: string;
	url: string;
};

type TreeNode = ReturnType<typeof source.getPageTree>["children"][number];

/** The sidebar's pages in order, with a folder's pages in its place. */
function flatten(nodes: TreeNode[]): TreeNode[] {
	return nodes.flatMap((node) =>
		node.type === "folder" ? [...(node.index ? [node.index] : []), ...flatten(node.children)] : [node],
	);
}

function nodeName(node: { name?: unknown }): string {
	return typeof node.name === "string" ? node.name : "";
}

export function listStops(): Stop[] {
	const stops: Stop[] = [];
	let group = "";
	let groupIndex = -1;

	const add = (node: TreeNode) => {
		if (node.type !== "page") {
			return;
		}
		const page = source.getPages().find((entry) => entry.url === node.url);
		stops.push({
			description: page?.data.description,
			group,
			groupIndex: Math.max(groupIndex, 0),
			title: page?.data.title ?? nodeName(node),
			url: node.url,
		});
	};

	for (const node of source.getPageTree().children) {
		if (node.type === "separator") {
			group = nodeName(node);
			groupIndex += 1;
		} else if (node.type === "folder") {
			group = nodeName(node);
			groupIndex += 1;
			for (const child of flatten([node])) {
				add(child);
			}
		} else {
			add(node);
		}
	}

	return stops;
}

/** One photo from the tour per group, so each part of the docs has its own place. */
export const GROUP_PHOTOS = ["upward", "badlands", "viaduct", "foundry"] as const;
export const HOME_PHOTO = "2fort";
