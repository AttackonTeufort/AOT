import defaultMdxComponents from "fumadocs-ui/mdx";
import type { MDXComponents } from "mdx/types";

import Notice from "@/components/notice";

export function getMDXComponents(components?: MDXComponents): MDXComponents {
	return { ...defaultMdxComponents, Callout: Notice, ...components };
}
