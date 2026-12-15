import defaultMdxComponents from "fumadocs-ui/mdx";
import type { MDXComponents } from "mdx/types";
import type { ComponentProps, ComponentType, JSX } from "react";

import { MdxImage } from "@/components/media-viewer";
import { Mermaid } from "@/components/mermaid";
import Notice from "@/components/notice";
import { isOwnAbsoluteLink } from "@/lib/own-links";

type LinkComponent = ComponentType<ComponentProps<"a">>;

/**
 * A page's links. Fumadocs (and the page's relative-link resolver, which
 * comes in as `inner`) opens every absolute address in a new tab; a link to
 * one of our own sites (the landing page, Renown) stays in this tab as a
 * plain link, so Back comes back here (lib/own-links.ts). Page links and
 * third-party links keep `inner`'s handling.
 */
function ownLinksInTab(inner: LinkComponent): (props: ComponentProps<"a">) => JSX.Element {
	return function MdxLink(props: ComponentProps<"a">): JSX.Element {
		if (typeof props.href === "string" && isOwnAbsoluteLink(props.href)) {
			const { rel: _rel, target: _target, ...rest } = props;
			return <a {...rest} />;
		}
		const Inner = inner;
		return <Inner {...props} />;
	};
}

export function getMDXComponents(components?: MDXComponents): MDXComponents {
	const inner = (components?.a ?? defaultMdxComponents.a) as LinkComponent;
	return {
		...defaultMdxComponents,
		Callout: Notice,
		img: MdxImage,
		Mermaid,
		...components,
		a: ownLinksInTab(inner),
	};
}
