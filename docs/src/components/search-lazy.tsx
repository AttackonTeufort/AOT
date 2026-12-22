"use client";

import dynamic from "next/dynamic";

/*
 * The search dialog (search.tsx), loaded as its own script the first time it
 * opens: its search engine and Markdown reader are the docs' largest scripts.
 */
export const LazyDocsSearch = dynamic(() => import("./search"), { ssr: false });
