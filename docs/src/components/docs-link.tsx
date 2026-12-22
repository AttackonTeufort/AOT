"use client";

import Link from "next/link";
import { type ComponentProps, useState } from "react";

/**
 * A link between docs pages that fetches its page only when a pointer or a
 * finger reaches it. Next's own link fetches every page in view as soon as it
 * can, and with each page its header photo at high priority: on a phone those
 * competed with this page's own photo, the last thing in the first screen.
 */
export function DocsLink({
	href = "#",
	onMouseEnter,
	onTouchStart,
	prefetch,
	...props
}: ComponentProps<"a"> & { prefetch?: boolean }) {
	const [reached, setReached] = useState(false);
	return (
		<Link
			{...props}
			href={href}
			onMouseEnter={(event) => {
				setReached(true);
				onMouseEnter?.(event);
			}}
			onTouchStart={(event) => {
				setReached(true);
				onTouchStart?.(event);
			}}
			prefetch={reached && prefetch !== false ? null : false}
		/>
	);
}
