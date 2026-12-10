"use client";

import type * as PageTree from "fumadocs-core/page-tree";
import { DocsLayout } from "fumadocs-ui/layouts/docs";
import { type ReactNode, useCallback } from "react";

import { SiteHeader } from "@/components/site-header";
import { baseOptions } from "@/lib/layout.shared";

/**
 * The docs layout under the floating header (components/site-header.tsx).
 * The header carries the name, search, the light switch and GitHub, so the
 * sidebar drops its own title and light switch and keeps the page tree, the
 * way back to the maps and, in the phone's drawer, GitHub.
 */
export function DocsShell({
	children,
	stars,
	tree,
}: {
	children: ReactNode;
	stars: number | null;
	tree: PageTree.Root;
}) {
	const Header = useCallback(() => <SiteHeader stars={stars} />, [stars]);
	return (
		<DocsLayout
			{...baseOptions(stars)}
			slots={{ header: Header, navTitle: NoTitle }}
			themeSwitch={{ enabled: false }}
			tree={tree}
		>
			{children}
		</DocsLayout>
	);
}

function NoTitle() {
	return null;
}
