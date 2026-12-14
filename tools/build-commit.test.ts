import { describe, expect, test } from "bun:test";
import { mkdtempSync, mkdirSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

import { buildCommit, buildTime, commitIn } from "./build-commit";
import { buildDefines } from "./sourcemod";

const COMMIT = "3d1fd35a0b1c2d3e4f5a6b7c8d9e0f1a2b3c4d5e";

/** A folder like GitHub's tarball of the repository: no .git, the stamped file. */
function tarball(stamp: string): string {
	const root = mkdtempSync(join(tmpdir(), "aot-build-commit-"));
	mkdirSync(join(root, "tools"));
	writeFileSync(join(root, "tools", "build-commit.txt"), stamp);
	return root;
}

describe("the commit of a build", () => {
	test("only a full commit hash counts", () => {
		expect(commitIn(`${COMMIT}\n`)).toBe(COMMIT);
		expect(commitIn("3d1fd35")).toBeNull();
		expect(commitIn("$Format:%H$")).toBeNull();
		expect(commitIn(undefined)).toBeNull();
	});

	test("AOT_COMMIT from the deploy comes first", () => {
		expect(buildCommit({ AOT_COMMIT: COMMIT })).toBe(COMMIT);
	});

	test("in a tarball, the commit git archive wrote; in a checkout the file holds only the placeholder", () => {
		const stamped = tarball(`${COMMIT}\n`);
		// The placeholder as it is in a checkout. Not read from this repository's file: in a
		// tarball (git archive, as the build VMs get the source) that file holds the commit.
		const placeholder = tarball("$Format:%H$\n");
		try {
			expect(buildCommit({}, stamped)).toBe(COMMIT);
			expect(buildCommit({}, placeholder)).toBeNull();
		} finally {
			rmSync(stamped, { force: true, recursive: true });
			rmSync(placeholder, { force: true, recursive: true });
		}
	});

	test("the build time is ISO 8601 in UTC, to the second", () => {
		expect(buildTime(new Date("2026-12-13T03:15:00.123Z"))).toBe("2026-12-13T03:15:00Z");
	});

	test("the plugin's stamp: commit and day as spcomp macros, only the day without a commit", () => {
		const now = new Date("2026-12-13T23:59:00Z");
		expect(buildDefines(COMMIT, now)).toEqual([`AOT_BUILD_COMMIT="${COMMIT}"`, 'AOT_BUILD_DATE="2026-12-13"']);
		expect(buildDefines(null, now)).toEqual(['AOT_BUILD_DATE="2026-12-13"']);
	});
});
