import defaultMdxComponents from "fumadocs-ui/mdx";
import type { MDXComponents } from "mdx/types";

import { Mermaid } from "@/components/mermaid";
import Notice from "@/components/notice";

export function getMDXComponents(components?: MDXComponents): MDXComponents {
	return { ...defaultMdxComponents, Callout: Notice, Mermaid, ...components };
}
