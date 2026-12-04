import { expect, test } from "bun:test";

import { docsPageJsonLd } from "./json-ld";

const page = {
	description: "How a wave ends.",
	image: "https://aot.titan.tf/docs/og/waves/image.png",
	title: "Winning and losing waves",
	url: "https://aot.titan.tf/docs/waves/",
};

function graph(data: ReturnType<typeof docsPageJsonLd>) {
	return data["@graph"] as Array<Record<string, unknown>>;
}

test("describes the page as a TechArticle with its breadcrumb", () => {
	const nodes = graph(docsPageJsonLd(page));
	expect(nodes.map((node) => node["@type"])).toEqual(["Organization", "WebSite", "TechArticle", "BreadcrumbList"]);
	const article = nodes[2];
	expect(article?.headline).toBe(page.title);
	expect(article?.mainEntityOfPage).toBe(page.url);
	expect(article?.image).toEqual([page.image]);
	expect(article && "dateModified" in article).toBe(false);
	// The source repo is private: no link to it anywhere in the page's data.
	expect(JSON.stringify(nodes)).not.toContain("github.com");
	const crumbs = nodes[3]?.itemListElement as Array<Record<string, unknown>>;
	expect(crumbs.at(-1)).toEqual({ "@type": "ListItem", item: page.url, name: page.title, position: 3 });
});

test("states the git date of last change when the page has one", () => {
	const nodes = graph(docsPageJsonLd({ ...page, lastModified: new Date("2026-12-01T10:00:00Z") }));
	expect(nodes[2]?.dateModified).toBe("2026-12-01T10:00:00.000Z");
});
