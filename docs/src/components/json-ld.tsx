import type { JsonLdData } from "@/lib/json-ld";

const lessThan = /</g;

/** Structured data for search engines, one script per graph. */
export default function JsonLd({ data }: { data: JsonLdData }) {
	// "<" is escaped so a page title can never close the script element.
	const html = JSON.stringify(data).replace(lessThan, "\u003c");
	return (
		<script
			// biome-ignore lint/security/noDangerouslySetInnerHtml: JSON built on the server from the docs' own pages
			dangerouslySetInnerHTML={{ __html: html }}
			type="application/ld+json"
		/>
	);
}
