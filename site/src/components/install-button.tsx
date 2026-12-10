"use client";

import { followRelease, type Release, releaseLabel } from "@web/release";
import { useEffect, useState } from "react";

// The hero's Install button: a link straight to the zip of AOT's latest
// release on GitHub, with its version (../../../web/release.ts). It shows the
// release the page was built with and swaps in GitHub's current one once the
// page is open. While there is no release it draws nothing.

export function InstallButton({ release: built }: { release: Release | null }) {
	const [release, setRelease] = useState(built);
	useEffect(() => followRelease(setRelease), []);
	if (release === null) {
		return null;
	}
	return (
		<a
			aria-label={releaseLabel(release)}
			className="aot-btn aot-btn--go aot-install"
			download
			href={release.zip}
			rel="noopener"
			title={`Download aot-${release.version}.zip`}
		>
			<svg aria-hidden className="aot-hero__icon" fill="currentColor" viewBox="0 0 24 24">
				<path d="M10.5 3h3v8.4l3-3 2.1 2.1L12 17.1l-6.6-6.6 2.1-2.1 3 3V3ZM4.5 18.5h15v2.75h-15V18.5Z" />
			</svg>
			Install
			<span className="aot-hero__chip">v{release.version}</span>
		</a>
	);
}
