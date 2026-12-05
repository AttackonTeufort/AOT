import { Fragment } from "react";

/*
 * The small Markdown that scripts/plugin-api/spec.ts writes into the OpenAPI
 * file's descriptions: paragraphs, "- " list items, `code` spans and the
 * &lt; &gt; escapes. Enough for the Returns block of an API reference entry,
 * which is drawn here rather than by fumadocs-openapi (api-reference.tsx).
 */

function decode(text: string): string {
	return text.replaceAll("&lt;", "<").replaceAll("&gt;", ">").replaceAll("&amp;", "&");
}

function Inline({ text }: { text: string }) {
	return (
		<>
			{text.split("`").map((part, index) =>
				// Odd parts sit between backticks.
				index % 2 === 1 ? <code key={`${index}-${part}`}>{part}</code> : <Fragment key={`${index}-${part}`}>{decode(part)}</Fragment>,
			)}
		</>
	);
}

export function ApiText({ text }: { text: string }) {
	const blocks = text.split("\n\n");
	const items = blocks.filter((block) => block.startsWith("- "));
	const paragraphs = blocks.filter((block) => !block.startsWith("- "));
	return (
		<>
			{paragraphs.map((block) => (
				<p key={block}>
					<Inline text={block} />
				</p>
			))}
			{items.length > 0 ? (
				<ul>
					{items.map((item) => (
						<li key={item}>
							<Inline text={item.slice(2)} />
						</li>
					))}
				</ul>
			) : null}
		</>
	);
}
