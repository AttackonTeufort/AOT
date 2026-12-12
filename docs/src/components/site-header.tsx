"use client";

import { useDocsLayout } from "fumadocs-ui/layouts/docs";
import { useTheme } from "fumadocs-ui/provider/base";
import { Moon, PanelLeft, Sun } from "lucide-react";
import { useEffect, useState } from "react";

import { GithubButton } from "@/components/github-button";
import { LANDING_URL } from "@/lib/site";

/**
 * The docs header: a floating bar inset from the window edges, like the Ryu
 * and Backstage docs, in the landing page's dress. The tower and the name
 * (to the docs home) with the orange "Docs" sticker, the way back to the
 * landing page's parts, search, the light switch, the GitHub button with the
 * repository's star count and the green "Play on Renown" button, as at the
 * end of the landing page. On a phone the landing links and GitHub step out
 * (GitHub stays in the sidebar drawer) and the drawer button joins the bar.
 * Styles: styles/site-header.css.
 */

const LANDING = LANDING_URL.replace(/\/$/, "");

/** The landing page's parts, by the ids of their headings (site/src/components/aot-site). */
const LANDING_LINKS = [
	[`${LANDING}/#tour`, "The tour"],
	[`${LANDING}/#locals-title`, "Robots"],
	[`${LANDING}/#blu`, "Join BLU"],
	[`${LANDING}/#board-title`, "Maps"],
] as const;

/** Renown runs AOT on its own servers (site/src/lib/renown-data.ts). */
const RENOWN_PLAY_URL = "https://renown.tf/play";

function LightsButton() {
	const { resolvedTheme, setTheme } = useTheme();
	const [mounted, setMounted] = useState(false);
	useEffect(() => setMounted(true), []);
	const dark = mounted && resolvedTheme === "dark";
	const Icon = dark ? Sun : Moon;
	return (
		<button
			aria-label={dark ? "Switch to day" : "Switch to night"}
			className="aot-bar-icon aot-bar-lights"
			onClick={() => setTheme(dark ? "light" : "dark")}
			type="button"
		>
			<Icon aria-hidden size={18} />
		</button>
	);
}

export function SiteHeader({ stars }: { stars: number | null }) {
	const { slots } = useDocsLayout();
	const SearchSm = slots.searchTrigger ? slots.searchTrigger.sm : null;
	const SearchFull = slots.searchTrigger ? slots.searchTrigger.full : null;
	const SidebarTrigger = slots.sidebar.trigger;

	return (
		<header className="aot-bar" id="aot-site-header">
			<div className="aot-bar__inner">
				<a className="aot-bar__brand" href="/docs/">
					{/* The tower, one colour: black by day, white by night. */}
					<span aria-hidden className="aot-nav-mark" />
					<b>Attack on Teufort</b>
					<small>Docs</small>
				</a>
				<nav aria-label="The landing page" className="aot-bar__links">
					{LANDING_LINKS.map(([href, label]) => (
						<a href={href} key={label}>
							{label}
						</a>
					))}
				</nav>
				<span className="aot-bar__spacer" />
				{SearchFull ? (
					<span className="aot-bar__wide">
						<SearchFull className="aot-bar-search" hideIfDisabled />
					</span>
				) : null}
				{SearchSm ? (
					<span className="aot-bar__phone">
						<SearchSm className="aot-bar-icon" hideIfDisabled />
					</span>
				) : null}
				<LightsButton />
				<span className="aot-bar__github">
					<GithubButton stars={stars} />
				</span>
				<a className="aot-bar__play" href={RENOWN_PLAY_URL} rel="noopener">
					Play on Renown
				</a>
				<span className="aot-bar__phone">
					<SidebarTrigger aria-label="Open the docs menu" className="aot-bar-icon">
						<PanelLeft aria-hidden size={19} />
					</SidebarTrigger>
				</span>
			</div>
		</header>
	);
}
