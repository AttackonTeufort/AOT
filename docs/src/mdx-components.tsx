import defaultMdxComponents from "fumadocs-ui/mdx";
import type { MDXComponents } from "mdx/types";
import type { ComponentProps } from "react";

import { MdxImage } from "@/components/media-viewer";
import { Mermaid } from "@/components/mermaid";
import Notice from "@/components/notice";
import { isOwnAbsoluteLink } from "@/lib/own-links";

const FumadocsLink = defaultMdxComponents.a;

/**
 * A link in a page. Fumadocs opens every absolute address in a new tab; a
 * link to one of our own sites (the landing page, Renown) stays in this tab
 * as a plain link, so Back comes back here (lib/own-links.ts). Page links
 * and third-party links keep Fumadocs' handling.
 */
function MdxLink(props: ComponentProps<"a">) {
	if (typeof props.href === "string" && isOwnAbsoluteLink(props.href)) {
		const { rel: _rel, target: _target, ...rest } = props;
		return <a {...rest} />;
	}
	return <FumadocsLink {...props} />;
}

export function getMDXComponents(components?: MDXComponents): MDXComponents {
	return { ...defaultMdxComponents, a: MdxLink, Callout: Notice, img: MdxImage, Mermaid, ...components };
}
