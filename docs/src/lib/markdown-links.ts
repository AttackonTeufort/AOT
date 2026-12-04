/*
 * The pages link to each other root-relative, as "/maps": the source's
 * baseUrl is "/" and the HTML pages add next.config's basePath when they
 * render. The plain Markdown copies (llms.mdx, llms-full.txt) are served as
 * they are, so there "/maps" would point at the site root, outside the docs.
 * These rewrite such links to the page's address: "/docs/maps/".
 */

/** A fenced code block's opening or closing line: ``` or ~~~. */
const FENCE = /^\s{0,3}(`{3,}|~{3,})/;

/**
 * On one line: inline code (left alone), a Markdown link or image
 * destination "](/x)", an attribute href="/x" or src="/x" (MDX components),
 * or a link reference definition "[x]: /x".
 */
const LINKS =
	/(`+)[\s\S]*?\1|(\]\(\s*<?)(\/[^\s)>]*)|(\b(?:href|src)=)(["'])(\/[^"']*)\5|(^\s{0,3}\[[^\]]+\]:\s*<?)(\/\S*?)(?=>|\s|$)/g;

/** Whether a root-relative address is outside the docs, so it needs the base path. */
function needsBase(url: string, base: string): boolean {
	if (url.startsWith("//")) {
		// Protocol-relative: another host.
		return false;
	}
	const rest = url.slice(base.length);
	return !(url.startsWith(base) && (rest === "" || /^[/?#]/.test(rest)));
}

/**
 * A root-relative docs address as served: under the base path, and a page
 * address ends in a slash (next.config: trailingSlash). A file (its last
 * part has a dot, like an image) keeps its name.
 */
export function docsHref(url: string, base: string): string {
	if (!url.startsWith("/") || !needsBase(url, base)) {
		return url;
	}
	const at = url.search(/[?#]/);
	const path = at === -1 ? url : url.slice(0, at);
	const suffix = at === -1 ? "" : url.slice(at);
	const last = path.slice(path.lastIndexOf("/") + 1);
	const slash = path.endsWith("/") || last.includes(".") ? "" : "/";
	return `${base}${path}${slash}${suffix}`;
}

/** Rewrites every root-relative link of a Markdown page to its address under the base path. */
export function rewriteDocLinks(markdown: string, base: string): string {
	let fence: string | undefined;
	return markdown
		.split("\n")
		.map((line) => {
			const marker = FENCE.exec(line)?.[1];
			if (fence !== undefined) {
				if (marker?.[0] === fence[0] && marker.length >= fence.length) {
					fence = undefined;
				}
				return line;
			}
			if (marker !== undefined) {
				fence = marker;
				return line;
			}
			return line.replace(
				LINKS,
				(match, _code, linkOpen, linkUrl, attr, quote, attrUrl, refOpen, refUrl) => {
					if (linkUrl !== undefined) return `${linkOpen}${docsHref(linkUrl, base)}`;
					if (attrUrl !== undefined) return `${attr}${quote}${docsHref(attrUrl, base)}${quote}`;
					if (refUrl !== undefined) return `${refOpen}${docsHref(refUrl, base)}`;
					return match;
				},
			);
		})
		.join("\n");
}
