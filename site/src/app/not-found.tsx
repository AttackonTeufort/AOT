import type { Metadata } from "next";

import { AotFooter } from "@/components/aot-site/aot-extras";
import { docsUrl } from "@/lib/site";

import "../styles/aot-site.css";
import "../styles/aot-site/lost.css";

// The page for an address that does not exist (/404.html). The web server
// answers with it under /docs/ too, so every link and picture starts at "/".

export const metadata: Metadata = {
	alternates: { canonical: null },
	title: "Page not found",
};

export default function NotFound() {
	return (
		<div className="aot aot-lost">
			<main className="aot-section aot-lost__main">
				<img
					alt=""
					className="aot-lost__robot"
					height={640}
					src="/assets/robots/march/sentry_buster.webp"
					width={360}
				/>
				<div className="aot-lost__text">
					<p className="aot-kicker">Wrong turn</p>
					<h1 className="aot-h2">No page here</h1>
					<p className="aot-lost__lede">
						This page may have moved, or the address has a typo. A Sentry
						Buster was the only one here.
					</p>
					<div className="aot-lost__ways">
						<a className="aot-btn aot-btn--go" href="/">
							Back to Teufort
						</a>
						<a className="aot-btn aot-btn--paper" href={docsUrl()}>
							Open the docs
						</a>
					</div>
				</div>
			</main>
			<AotFooter />
		</div>
	);
}
