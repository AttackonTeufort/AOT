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

/** A Markdown image "![alt](url "title")"; group 1 is the url. */
const IMAGE = /!\[(?:[^\]\\]|\\.)*\]\(\s*<?([^\s)>]+)>?(?:\s+["'(][^)]*)?\)/g;

/** The images of a page's source that the MDX build imports, in order: the local ones. */
function importedImages(raw: string): string[] {
	const urls: string[] = [];
	let fence: string | undefined;
	for (const line of raw.split("\n")) {
		const marker = FENCE.exec(line)?.[1];
		if (fence !== undefined) {
			if (marker?.[0] === fence[0] && marker.length >= fence.length) fence = undefined;
			continue;
		}
		if (marker !== undefined) {
			fence = marker;
			continue;
		}
		for (const [, url] of line.replace(/(`+)[\s\S]*?\1/g, "").matchAll(IMAGE)) {
			if (url && !/^(?:[a-z][a-z0-9+.-]*:|\/\/)/i.test(url)) urls.push(url);
		}
	}
	return urls;
}

/**
 * The processed Markdown names each local image by the variable the MDX build
 * imports it as (src="__img0"), which is no address. This puts back each
 * image's address from the page's source, in the same order.
 */
export function restoreImageSources(processed: string, raw: string): string {
	const urls = importedImages(raw);
	return processed.replace(/\bsrc=(?:"__img(\d+)"|\{__img(\d+)\})/g, (match, quoted, braced) => {
		const url = urls[Number(quoted ?? braced)];
		return url === undefined ? match : `src="${url}"`;
	});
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
