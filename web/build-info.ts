// Which build of aot.titan.tf a page is: the AOT release it describes, the
// commit it was built from and when. tools/web.ts gives the landing (site/)
// and the docs (docs/) the same values (AOT_VERSION, AOT_COMMIT,
// AOT_BUILT_AT) and writes them into /version.json next to the build id that
// open pages poll (fresh-build.ts), so people and agents can check a deploy
// landed. The pages show "Version 1.1.2 · Build abc1234" at their foot, the
// build linked to its commit on GitHub; a build with no commit has no link.

import { AOT_URL } from "./github";

/** What a web build was made from. Null: not known (a dev build). */
export interface BuildInfo {
	/** When it was built, ISO 8601 in UTC. */
	builtAt: string | null;
	/** The full commit hash. */
	commit: string | null;
	/** AOT's release version (AOT_VERSION in aot.sp, the CHANGELOG's newest section). */
	version: string | null;
}

/** /version.json: the build id fresh-build.ts polls, and what that build is. */
export interface VersionFile {
	build: string;
	builtAt: string | null;
	commit: string | null;
	url: string | null;
	version: string | null;
}

export function isCommit(value: unknown): value is string {
	return typeof value === "string" && /^[0-9a-f]{40}$/.test(value);
}

/** The commit's page on GitHub. */
export function commitUrl(commit: string): string {
	return `${AOT_URL}/commit/${commit}`;
}

/** The short hash people read: the first seven characters, as git shows it. */
export function shortCommit(commit: string): string {
	return commit.slice(0, 7);
}

/** The build the pages were made as, from tools/web.ts's environment; null for what is missing or malformed. */
export function buildInfoFromEnv(env: Record<string, string | undefined>): BuildInfo {
	const commit = env.AOT_COMMIT?.trim().toLowerCase();
	const version = env.AOT_VERSION?.trim();
	const builtAt = env.AOT_BUILT_AT?.trim();
	return {
		builtAt: builtAt && /^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(\.\d+)?Z$/.test(builtAt) ? builtAt : null,
		commit: isCommit(commit) ? commit : null,
		version: version && /^\d+\.\d+\.\d+[\w.-]*$/.test(version) ? version : null,
	};
}

/** The environment tools/web.ts gives both builds, read back by buildInfoFromEnv. */
export function buildInfoEnv(info: BuildInfo): Record<string, string> {
	const env: Record<string, string> = {};
	if (info.builtAt) env.AOT_BUILT_AT = info.builtAt;
	if (info.commit) env.AOT_COMMIT = info.commit;
	if (info.version) env.AOT_VERSION = info.version;
	return env;
}

/** The answer of /version.json. `build` stays the id the pages carry (fresh-build.ts). */
export function versionFile(build: string, info: BuildInfo): VersionFile {
	return {
		build,
		builtAt: info.builtAt,
		commit: info.commit,
		url: info.commit ? commitUrl(info.commit) : null,
		version: info.version,
	};
}

/** The foot line's parts: "Version <version> · Build <build>", the build linked when there is a commit. Null without a version. */
export function buildLine(info: BuildInfo): { build: string; url: string | null; version: string } | null {
	if (!info.version) {
		return null;
	}
	return {
		build: info.commit ? shortCommit(info.commit) : "local",
		url: info.commit ? commitUrl(info.commit) : null,
		version: info.version,
	};
}
