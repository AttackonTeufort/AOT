// The commit a build is made from, for the build number of the website
// (tools/web.ts, /version.json and the pages' foot) and of the plugin
// (tools/sourcemod.ts, sm_version in the game), in this order:
//
// 1. AOT_COMMIT, from whoever runs the build and knows the commit (a deploy).
// 2. git, in a checkout (CI, a dev machine, Renown's pinned copy).
// 3. tools/build-commit.txt in a tarball of GitHub's (codeload.github.com,
//    the aot.titan.tf builder): git archive writes the commit into it, since
//    .gitattributes marks it export-subst. In a checkout it holds only the
//    placeholder.
//
// None of them: null, and the build says it has no commit.

import { spawnSync } from "node:child_process";
import { readFileSync } from "node:fs";
import { join } from "node:path";

import { isCommit } from "../web/build-info";
import { repoRoot } from "./aot-files";

/** The full commit hash in a text (an environment value, git's answer, the file), or null. */
export function commitIn(text: string | undefined | null): string | null {
	const value = text?.trim().toLowerCase();
	return isCommit(value) ? value : null;
}

export function buildCommit(env: Record<string, string | undefined> = process.env, root = repoRoot): string | null {
	const given = commitIn(env.AOT_COMMIT);
	if (given) {
		return given;
	}
	const git = spawnSync("git", ["rev-parse", "--verify", "HEAD"], { cwd: root, encoding: "utf8" });
	const checkout = git.status === 0 ? commitIn(git.stdout) : null;
	if (checkout) {
		return checkout;
	}
	try {
		return commitIn(readFileSync(join(root, "tools", "build-commit.txt"), "utf8"));
	} catch {
		return null;
	}
}

/** A time as the build stamps it: ISO 8601 in UTC, to the second. */
export function buildTime(now = new Date()): string {
	return now.toISOString().replace(/\.\d+Z$/, "Z");
}
