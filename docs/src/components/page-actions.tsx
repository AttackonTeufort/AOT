import { buttonVariants } from "fumadocs-ui/components/ui/button";
import { Popover, PopoverContent, PopoverTrigger } from "fumadocs-ui/components/ui/popover";
import { MarkdownCopyButton } from "fumadocs-ui/layouts/docs/page";
import { ChevronDown, ExternalLink, FileText } from "lucide-react";

/*
 * "Copy Markdown" and an "Open" menu above each page. Fumadocs' own menu
 * builds the page address from the router, which leaves out the /docs base
 * path, so this one takes the full address from the server.
 */
export default function PageActions({
	githubUrl,
	markdownUrl,
	pageUrl,
}: {
	githubUrl: string;
	/** Root-relative, with /docs: the copy button fetches it as it is. */
	markdownUrl: string;
	/** The page's absolute address, which the assistants are asked to read. */
	pageUrl: string;
}) {
	const q = `Read ${pageUrl}, I want to ask questions about it.`;
	const items = [
		{ href: `https://chatgpt.com/?${new URLSearchParams({ hints: "search", prompt: q })}`, title: "Open in ChatGPT" },
		{ href: `https://claude.ai/new?${new URLSearchParams({ q })}`, title: "Open in Claude" },
		{ href: `https://cursor.com/link/prompt?${new URLSearchParams({ text: q })}`, title: "Open in Cursor" },
		{ href: githubUrl, title: "Open in GitHub" },
		{ href: markdownUrl, title: "View as Markdown" },
	];

	return (
		<div className="aot-page-actions">
			<MarkdownCopyButton markdownUrl={markdownUrl} />
			<Popover>
				<PopoverTrigger className={buttonVariants({ color: "secondary", size: "sm" })}>
					Open
					<ChevronDown aria-hidden className="size-3.5" />
				</PopoverTrigger>
				<PopoverContent className="flex flex-col">
					{items.map((item) => (
						<a
							className="inline-flex items-center gap-2 rounded-lg p-2 text-sm hover:bg-fd-accent hover:text-fd-accent-foreground"
							href={item.href}
							key={item.title}
							rel="noreferrer noopener"
							target="_blank"
						>
							{item.href === markdownUrl ? <FileText aria-hidden className="size-4" /> : null}
							{item.title}
							<ExternalLink aria-hidden className="ms-auto size-3.5" />
						</a>
					))}
				</PopoverContent>
			</Popover>
		</div>
	);
}
