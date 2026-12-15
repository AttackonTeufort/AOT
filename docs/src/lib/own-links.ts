/*
 * Which links in a page go to our own sites. The landing page, these docs
 * (both on aot.titan.tf, tools/web.ts) and Renown, which runs AOT's servers,
 * read as one product: their links open in the same tab, with no new-tab
 * icon, so Back returns to the page the reader came from. Links to anyone
 * else (GitHub, Steam, Bun, the AlliedModders forums) open a new tab.
 */

/** Our hosts. A subdomain of one counts too (www.renown.tf). */
const OWN_HOSTS = ["aot.titan.tf", "titan.tf", "renown.tf"] as const;

/** Whether a host is one of ours: one of OWN_HOSTS, a subdomain of one, or the host the docs are served on. */
export function isOwnHost(host: string, servedOn?: string): boolean {
	const name = host.toLowerCase();
	if (servedOn && name === servedOn.toLowerCase()) {
		return true;
	}
	return OWN_HOSTS.some((own) => name === own || name.endsWith(`.${own}`));
}

/**
 * Whether a link's address is an absolute web address on one of our hosts
 * ("https://renown.tf/play", "//aot.titan.tf/"). Relative addresses, page
 * anchors and other schemes (mailto:, steam:) are not: the docs' own router
 * handles the first two, and the rest are not pages of ours.
 */
export function isOwnAbsoluteLink(href: string, servedOn?: string): boolean {
	if (!/^(https?:)?\/\//i.test(href)) {
		return false;
	}
	try {
		return isOwnHost(new URL(href, "https://aot.titan.tf").hostname, servedOn);
	} catch {
		return false;
	}
}
