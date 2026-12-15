import { expect, test } from "bun:test";

import { isOwnAbsoluteLink, isOwnHost } from "./own-links";

test("our hosts and their subdomains are ours", () => {
	expect(isOwnHost("aot.titan.tf")).toBe(true);
	expect(isOwnHost("titan.tf")).toBe(true);
	expect(isOwnHost("renown.tf")).toBe(true);
	expect(isOwnHost("www.renown.tf")).toBe(true);
	expect(isOwnHost("AOT.Titan.TF")).toBe(true);
});

test("look-alike and third-party hosts are not ours", () => {
	expect(isOwnHost("github.com")).toBe(false);
	expect(isOwnHost("steamcommunity.com")).toBe(false);
	expect(isOwnHost("notrenown.tf")).toBe(false);
	expect(isOwnHost("renown.tf.example.com")).toBe(false);
});

test("the host the docs are served on counts as ours", () => {
	expect(isOwnHost("aot.example.org", "aot.example.org")).toBe(true);
	expect(isOwnHost("aot.example.org")).toBe(false);
});

test("absolute links to our sites are own links", () => {
	expect(isOwnAbsoluteLink("https://renown.tf")).toBe(true);
	expect(isOwnAbsoluteLink("https://renown.tf/play")).toBe(true);
	expect(isOwnAbsoluteLink("https://aot.titan.tf/#board-title")).toBe(true);
	expect(isOwnAbsoluteLink("http://aot.titan.tf/docs/maps/")).toBe(true);
	expect(isOwnAbsoluteLink("//aot.titan.tf/")).toBe(true);
});

test("third-party, relative and non-web links are not own absolute links", () => {
	expect(isOwnAbsoluteLink("https://github.com/AttackonTeufort/AOT")).toBe(false);
	expect(isOwnAbsoluteLink("https://steamcommunity.com/sharedfiles/filedetails/?id=1")).toBe(false);
	expect(isOwnAbsoluteLink("/maps")).toBe(false);
	expect(isOwnAbsoluteLink("#where-to-start")).toBe(false);
	expect(isOwnAbsoluteLink("mailto:someone@renown.tf")).toBe(false);
	expect(isOwnAbsoluteLink("https://")).toBe(false);
});
