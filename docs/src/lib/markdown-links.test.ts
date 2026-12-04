import { expect, test } from "bun:test";

import { docsHref, rewriteDocLinks } from "./markdown-links";

const BASE = "/docs";

test("a root-relative page link gets the base path and a trailing slash", () => {
	expect(docsHref("/maps", BASE)).toBe("/docs/maps/");
	expect(docsHref("/", BASE)).toBe("/docs/");
	expect(docsHref("/maps/", BASE)).toBe("/docs/maps/");
	expect(docsHref("/api/natives", BASE)).toBe("/docs/api/natives/");
});

test("the slash goes before a heading anchor or a query", () => {
	expect(docsHref("/blu#the-bomb-and-the-intelligence", BASE)).toBe("/docs/blu/#the-bomb-and-the-intelligence");
	expect(docsHref("/missions?tab=1#x", BASE)).toBe("/docs/missions/?tab=1#x");
});

test("files keep their name, addresses already under the base and other hosts stay as they are", () => {
	expect(docsHref("/assets/maps/2fort.webp", BASE)).toBe("/docs/assets/maps/2fort.webp");
	expect(docsHref("/docs/maps/", BASE)).toBe("/docs/maps/");
	expect(docsHref("/docs", BASE)).toBe("/docs");
	expect(docsHref("/docs#top", BASE)).toBe("/docs#top");
	expect(docsHref("/docsearch", BASE)).toBe("/docs/docsearch/");
	expect(docsHref("//example.com/maps", BASE)).toBe("//example.com/maps");
	expect(docsHref("https://aot.titan.tf/maps", BASE)).toBe("https://aot.titan.tf/maps");
	expect(docsHref("#where-to-start", BASE)).toBe("#where-to-start");
	expect(docsHref("maps", BASE)).toBe("maps");
});

test("rewrites Markdown links, images, MDX hrefs and reference definitions", () => {
	const page = [
		"See [Add a map](/maps) and [Humans on BLU](/blu#the-bomb-and-the-intelligence).",
		"| Run AOT on another map | [Add a map](/maps) | [Missions](/missions) |",
		'<Card title="Install" href="/install" description="Put AOT on a TF2 server." />',
		"![2Fort](/assets/maps/2fort.webp 'The map')",
		"[settings]: /settings",
		"Elsewhere: [TF2](https://wiki.teamfortress.com/) and [this page](#top).",
	].join("\n");
	expect(rewriteDocLinks(page, BASE)).toBe(
		[
			"See [Add a map](/docs/maps/) and [Humans on BLU](/docs/blu/#the-bomb-and-the-intelligence).",
			"| Run AOT on another map | [Add a map](/docs/maps/) | [Missions](/docs/missions/) |",
			'<Card title="Install" href="/docs/install/" description="Put AOT on a TF2 server." />',
			"![2Fort](/docs/assets/maps/2fort.webp 'The map')",
			"[settings]: /docs/settings/",
			"Elsewhere: [TF2](https://wiki.teamfortress.com/) and [this page](#top).",
		].join("\n"),
	);
});

test("leaves code alone: fenced blocks and inline code", () => {
	const page = [
		"Run `[x](/maps)` as it is, but [this](/maps) is a link.",
		"````md",
		"[Add a map](/maps)",
		"```",
		"still code: a shorter fence does not close it [x](/maps)",
		"````",
		"~~~",
		'<a href="/maps">',
		"~~~",
		"[After](/maps)",
	].join("\n");
	expect(rewriteDocLinks(page, BASE)).toBe(
		[
			"Run `[x](/maps)` as it is, but [this](/docs/maps/) is a link.",
			"````md",
			"[Add a map](/maps)",
			"```",
			"still code: a shorter fence does not close it [x](/maps)",
			"````",
			"~~~",
			'<a href="/maps">',
			"~~~",
			"[After](/docs/maps/)",
		].join("\n"),
	);
});

test("rewriting twice changes nothing more", () => {
	const once = rewriteDocLinks("[Add a map](/maps) [Home](/)", BASE);
	expect(once).toBe("[Add a map](/docs/maps/) [Home](/docs/)");
	expect(rewriteDocLinks(once, BASE)).toBe(once);
});
