import { buttonVariants } from "fumadocs-ui/components/ui/button";
import { Popover, PopoverContent, PopoverTrigger } from "fumadocs-ui/components/ui/popover";
import { MarkdownCopyButton } from "fumadocs-ui/layouts/docs/page";
import { ChevronDown, ExternalLink, FileText } from "lucide-react";

import { DOCS_BASE } from "@/lib/site";

/*
 * "Copy Markdown" and an "Open" menu above each page. Fumadocs' own menu
 * builds the page address from the router, which leaves out the /docs base
 * path, so this one takes the full address from the server.
 */
export default function PageActions({
	markdownUrl,
	pageUrl,
}: {
	/** Root-relative, with /docs. */
	markdownUrl: string;
	/** The page's absolute address, which the assistants are asked to read. */
	pageUrl: string;
}) {
	const q = `Read ${pageUrl}, I want to ask questions about it.`;
	const items = [
		{ href: `https://chatgpt.com/?${new URLSearchParams({ hints: "search", prompt: q })}`, title: "Open in ChatGPT" },
		{ href: `https://claude.ai/new?${new URLSearchParams({ q })}`, title: "Open in Claude" },
		{ href: `https://cursor.com/link/prompt?${new URLSearchParams({ text: q })}`, title: "Open in Cursor" },
		{ href: markdownUrl, title: "View as Markdown" },
	];

	return (
		<div className="aot-page-actions">
			{/* Fumadocs puts /docs in front by itself; twice is a 404 (#120). */}
			<MarkdownCopyButton markdownUrl={markdownUrl.slice(DOCS_BASE.length)} />
			<Popover>
				<PopoverTrigger className={buttonVariants({ color: "secondary", size: "sm" })}>
					Open
					<ChevronDown aria-hidden className="size-3.5" />
				</PopoverTrigger>
				<PopoverContent align="end" className="flex flex-col" collisionPadding={16}>
					{items.map((item) => {
						// The page's own Markdown copy is ours: same tab, so Back
						// returns to the page. The assistants open in a new tab.
						const own = item.href === markdownUrl;
						return (
							<a
								className="inline-flex items-center gap-2 rounded-lg p-2 text-sm hover:bg-fd-accent hover:text-fd-accent-foreground"
								href={item.href}
								key={item.title}
								rel={own ? undefined : "noreferrer noopener"}
								target={own ? undefined : "_blank"}
							>
								{own ? <FileText aria-hidden className="size-4" /> : null}
								{item.title}
								{own ? null : <ExternalLink aria-hidden className="ms-auto size-3.5" />}
							</a>
						);
					})}
				</PopoverContent>
			</Popover>
		</div>
	);
}
