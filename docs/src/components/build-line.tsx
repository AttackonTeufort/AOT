import { buildInfoFromEnv, buildLine } from "@web/build-info";

/**
 * Which build of the docs this is, last on every page: "Version 1.1.2 ·
 * Build abc1234", the build linked to its commit on GitHub. tools/web.ts
 * gives the values (web/build-info.ts); a bare next build has none and shows
 * nothing, a build with no commit shows no link.
 */
export default function BuildLine() {
	const line = buildLine(buildInfoFromEnv(process.env));
	if (!line) {
		return null;
	}
	return (
		<p className="aot-build">
			Version {line.version} · Build {line.url ? <a href={line.url}>{line.build}</a> : line.build}
		</p>
	);
}
