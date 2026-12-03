import type { ReactNode } from "react";

type Props = {
	children?: ReactNode;
	title?: ReactNode;
	type?: "error" | "info" | "warn" | "warning";
};

/**
 * A note in the page, written <Callout> in the pages. It is a dark panel with
 * a sticker, as the landing page's "watch out for" panels: cyan for something
 * good to know, red for something that breaks a server.
 */
export default function Notice({ children, title, type = "info" }: Props) {
	const warn = type !== "info";

	return (
		<aside className="aot-notice" data-kind={warn ? "warn" : "info"}>
			<span className="aot-notice__tag">{warn ? "Watch out" : "Good to know"}</span>
			{title ? <p className="aot-notice__title">{title}</p> : null}
			<div className="aot-notice__body">{children}</div>
		</aside>
	);
}
