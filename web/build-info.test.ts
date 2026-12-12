import { describe, expect, test } from "bun:test";

import { buildInfoEnv, buildInfoFromEnv, buildLine, commitUrl, versionFile } from "./build-info";
import { deployedBuild } from "./fresh-build";

const COMMIT = "3d1fd35a0b1c2d3e4f5a6b7c8d9e0f1a2b3c4d5e";

describe("the build of a web page", () => {
	test("tools/web.ts's environment is read back as it was given", () => {
		const info = { builtAt: "2026-12-13T03:15:00Z", commit: COMMIT, version: "1.1.2" };
		expect(buildInfoFromEnv(buildInfoEnv(info))).toEqual(info);
	});

	test("missing or malformed values are not known, never shown as given", () => {
		expect(buildInfoFromEnv({})).toEqual({ builtAt: null, commit: null, version: null });
		expect(
			buildInfoFromEnv({ AOT_BUILT_AT: "yesterday", AOT_COMMIT: "3d1fd35", AOT_VERSION: "<b>1</b>" })
		).toEqual({ builtAt: null, commit: null, version: null });
		expect(buildInfoFromEnv({ AOT_COMMIT: ` ${COMMIT.toUpperCase()}\n` }).commit).toBe(COMMIT);
	});

	test("/version.json keeps the build id the pages poll and adds what the build is", () => {
		const file = versionFile("3d1fd35a0b1c-20261213T031500Z", {
			builtAt: "2026-12-13T03:15:00Z",
			commit: COMMIT,
			version: "1.1.2",
		});
		expect(file).toEqual({
			build: "3d1fd35a0b1c-20261213T031500Z",
			builtAt: "2026-12-13T03:15:00Z",
			commit: COMMIT,
			url: `https://github.com/AttackonTeufort/AOT/commit/${COMMIT}`,
			version: "1.1.2",
		});
		// What an open page reads from it (fresh-build.ts) is the build id alone.
		expect(deployedBuild(JSON.parse(JSON.stringify(file)))).toBe("3d1fd35a0b1c-20261213T031500Z");
	});

	test("a build with no commit has no link", () => {
		const info = { builtAt: "2026-12-13T03:15:00Z", commit: null, version: "1.1.2" };
		expect(versionFile("build-20261213T031500Z", info).url).toBeNull();
		expect(buildLine(info)).toEqual({ build: "local", url: null, version: "1.1.2" });
	});

	test("the foot line: the version and the short commit, linked", () => {
		expect(buildLine({ builtAt: null, commit: COMMIT, version: "1.1.2" })).toEqual({
			build: "3d1fd35",
			url: commitUrl(COMMIT),
			version: "1.1.2",
		});
		expect(buildLine({ builtAt: null, commit: COMMIT, version: null })).toBeNull();
	});
});
