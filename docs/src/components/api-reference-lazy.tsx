"use client";

import dynamic from "next/dynamic";

/*
 * The API reference body (api-reference.tsx), loaded as its own script: only
 * the API reference pages need it, so the written pages do not download it.
 */
export const LazyAPIReference = dynamic(() =>
	import("./api-reference").then((mod) => mod.APIReference),
);
