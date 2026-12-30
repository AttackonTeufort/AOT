"use client";

import { staticClient } from "fumadocs-core/search/client/orama-static";
import { useDocsSearch } from "fumadocs-core/search/client";
import {
	SearchDialog,
	SearchDialogClose,
	SearchDialogContent,
	SearchDialogHeader,
	SearchDialogIcon,
	SearchDialogInput,
	SearchDialogList,
	SearchDialogOverlay,
	type SharedProps,
} from "fumadocs-ui/components/dialog/search";

// Search runs in the browser on the index built at /docs/api/search.json. The
// web server compresses it by its name: without .json it is sent whole.
const client = staticClient({ from: "/docs/api/search.json" });

export default function DocsSearch(props: SharedProps) {
	const { search, setSearch, query } = useDocsSearch({ client });

	return (
		<SearchDialog
			isLoading={query.isLoading}
			onSearchChange={setSearch}
			search={search}
			{...props}
		>
			<SearchDialogOverlay />
			<SearchDialogContent className="aot-search">
				<SearchDialogHeader>
					<SearchDialogIcon />
					<SearchDialogInput placeholder="Search the docs" />
					<SearchDialogClose />
				</SearchDialogHeader>
				<SearchDialogList className="aot-search__list" items={query.data !== "empty" ? query.data : null} />
			</SearchDialogContent>
		</SearchDialog>
	);
}
