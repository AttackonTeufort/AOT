import { createFromSource } from "fumadocs-core/search/server";

import { source } from "@/lib/source";

// Built once with the pages: the search dialog downloads this index and
// searches in the browser, so the docs need no server.
export const revalidate = false;
export const { staticGET: GET } = createFromSource(source);
