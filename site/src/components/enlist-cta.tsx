// How to play AOT on Renown, the community that runs it on its own servers.
// This site is static and knows nothing of Renown's accounts, so it links to
// renown.tf, which sends a visitor to Play or to the enlist list, whichever
// is open. A server owner running AOT alone needs none of this: see the
// host note on the page.

import { RENOWN_URL } from "@/lib/renown-data";

/** A link to Renown, which opens Play or the enlist list. */
export function PlayOrEnlistLink({
	className,
	enlistLabel = "Enlist now",
}: {
	className?: string;
	enlistLabel?: string;
	/** Renown picks Play or Enlist itself once the visitor arrives. */
	playLabel?: string;
}) {
	return (
		<a className={className} href={RENOWN_URL} rel="noopener">
			{enlistLabel}
		</a>
	);
}

/** The three steps to a match on Renown. */
export function JoinSteps() {
	return (
		<ol>
			<li>
				<b>Sign in with Steam</b> on renown.tf, so your progress follows you.
			</li>
			<li>
				<b>Queue for Missions or Expeditions</b> and press the big button. TF2
				opens and drops you in. Before the doors open, signing in puts you on
				the list.
			</li>
			<li>
				<b>Bring friends.</b> Up to ten mercs a server. The robots have plenty
				to go around.
			</li>
		</ol>
	);
}
