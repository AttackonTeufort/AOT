// Where to play AOT on Renown, the community that runs it on its own servers.
// This site is static and knows nothing of Renown's accounts, so it links to
// Renown's Play page, which shows the playlists and what to do next. A server
// owner running AOT alone needs none of this: see the host note on the page.

import { RENOWN_PLAY_URL } from "@/lib/renown-data";

/** A link to Renown's Play page. */
export function PlayOnRenownLink({
	className,
	label = "Play on Renown",
}: {
	className?: string;
	label?: string;
}) {
	return (
		<a className={className} href={RENOWN_PLAY_URL} rel="noopener">
			{label}
		</a>
	);
}
