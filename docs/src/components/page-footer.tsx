import { DocsLink } from "@/components/docs-link";
import type { Stop } from "@/lib/stops";

/** The pages either side of this one, as two postcards. */
export default function PageFooter({ next, previous }: { next?: Stop; previous?: Stop }) {
	if (!previous && !next) {
		return null;
	}

	return (
		<nav aria-label="More pages" className="aot-foot">
			{previous ? (
				<DocsLink className="aot-foot__card" data-way="back" href={previous.url}>
					<span className="aot-foot__way">Previous stop</span>
					<span className="aot-foot__name">{previous.title}</span>
				</DocsLink>
			) : (
				<span />
			)}
			{next ? (
				<DocsLink className="aot-foot__card" data-way="on" href={next.url}>
					<span className="aot-foot__way">Next stop</span>
					<span className="aot-foot__name">{next.title}</span>
				</DocsLink>
			) : null}
		</nav>
	);
}
