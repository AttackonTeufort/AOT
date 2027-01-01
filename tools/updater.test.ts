// The files for SourceMod's Updater plugin (tools/updater.ts): which release
// files it keeps current, where it fetches and saves each, and update.txt as
// Updater reads it.
//
//   bun test tools

import { describe, expect, test } from "bun:test";
import { spawnSync } from "node:child_process";
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";

import { aotVersion } from "./aot-files";
import { updateFileText, updaterFile, updaterNotes } from "./updater";

/**
 * update.txt read the way Updater reads it (scripting/updater/filesys.sp):
 * each value under "<innermost section>-><key>", lower case.
 */
function readLikeUpdater(text: string): Map<string, string[]> {
	const values = new Map<string, string[]>();
	const sections: string[] = [];
	for (const line of text.split("\n")) {
		const strings = [...line.matchAll(/"([^"]*)"/g)].map((match) => match[1] as string);
		if (line.trim() === "}") sections.pop();
		else if (strings.length === 1) sections.push(strings[0] as string);
		else if (strings.length === 2) {
			const key = `${sections.at(-1)}->${strings[0]}`.toLowerCase();
			values.set(key, [...(values.get(key) ?? []), strings[1] as string]);
		}
	}
	return values;
}

describe("updaterFile", () => {
	test("SourceMod files are Path_SM, fetched without addons/sourcemod", () => {
		expect(updaterFile("addons/sourcemod/plugins/aot.smx")).toEqual({
			kind: "Plugin",
			listed: "Path_SM/plugins/aot.smx",
			url: "plugins/aot.smx",
			to: "addons/sourcemod/plugins/aot.smx",
		});
		expect(updaterFile("addons/sourcemod/configs/aot/maps/ctf_2fort.ini")?.listed).toBe("Path_SM/configs/aot/maps/ctf_2fort.ini");
	});
	test("game files are Path_Mod", () => {
		expect(updaterFile("scripts/population/ctf_2fort_adv_overclock.pop")).toMatchObject({
			kind: "Plugin",
			listed: "Path_Mod/scripts/population/ctf_2fort_adv_overclock.pop",
			url: "scripts/population/ctf_2fort_adv_overclock.pop",
		});
		expect(updaterFile("cfg/aot_workshop_maps.cfg")?.listed).toBe("Path_Mod/cfg/aot_workshop_maps.cfg");
	});
	test("the source is a Source file, fetched only with sm_updater 3", () => {
		expect(updaterFile("addons/sourcemod/scripting/aot.sp")?.kind).toBe("Source");
		expect(updaterFile("addons/sourcemod/scripting/include/aot.inc")?.kind).toBe("Source");
	});
	test("the owner's settings, the README and the licenses are left alone", () => {
		expect(updaterFile("cfg/sourcemod/aot.cfg")).toBeNull();
		expect(updaterFile("README.md")).toBeNull();
		expect(updaterFile("LICENSE")).toBeNull();
		expect(updaterFile("LICENSE-CONTENT.md")).toBeNull();
		expect(updaterFile("THIRD_PARTY.md")).toBeNull();
	});
	test("a path part longer than Updater keeps fails", () => {
		expect(() => updaterFile(`scripts/population/${"x".repeat(64)}.pop`)).toThrow("too long");
	});
});

describe("updaterNotes", () => {
	test("the summary, each headline and the release page, in plain text", () => {
		const notes = updaterNotes("1.2.3", "Giants fit.\n\n### New\n\n- **Every `mission`.** Long text.\n- **A [link](x) \"quoted\".** More.\n");
		expect(notes).toEqual(["Giants fit.", "Every mission", "A link 'quoted'", "Release notes: https://github.com/AttackonTeufort/AOT/releases/tag/v1.2.3"]);
	});
});

describe("updateFileText", () => {
	const smx = updaterFile("addons/sourcemod/plugins/aot.smx");
	const pop = updaterFile("scripts/population/a.pop");
	const source = updaterFile("addons/sourcemod/scripting/aot.sp");
	if (!smx || !pop || !source) throw new Error("no files");

	test("Updater reads the version, the notes and every file", () => {
		const read = readLikeUpdater(updateFileText({ version: "1.2.3", notes: ["One", "Two"], files: [source, pop, smx] }));
		expect(read.get("version->latest")).toEqual(["1.2.3"]);
		expect(read.get("version->previous")).toBeUndefined();
		expect(read.get("information->notes")).toEqual(["One", "Two"]);
		expect(read.get("files->plugin")).toEqual(["Path_Mod/scripts/population/a.pop", "Path_SM/plugins/aot.smx"]);
		expect(read.get("files->source")).toEqual(["Path_SM/scripting/aot.sp"]);
		expect(read.get("patch->plugin")).toBeUndefined();
	});
	test("with a previous version, its servers fetch only the patch", () => {
		const read = readLikeUpdater(updateFileText({ version: "1.2.3", previous: "1.2.2", notes: [], files: [smx, pop], patch: [smx] }));
		expect(read.get("version->previous")).toEqual(["1.2.2"]);
		expect(read.get("patch->plugin")).toEqual(["Path_SM/plugins/aot.smx"]);
		expect(read.get("files->plugin")).toHaveLength(2);
	});
});

describe("bun tools/updater.ts", () => {
	test("writes update.txt and each file where Updater fetches it", async () => {
		const root = mkdtempSync(join(tmpdir(), "aot-updater-"));
		try {
			const put = (folder: string, path: string, text: string) => {
				mkdirSync(dirname(join(root, folder, path)), { recursive: true });
				writeFileSync(join(root, folder, path), text);
			};
			for (const [path, text] of [
				["addons/sourcemod/plugins/aot.smx", "new plugin"],
				["scripts/population/a.pop", "same"],
				["cfg/sourcemod/aot.cfg", "settings"],
				["README.md", "readme"],
			]) {
				put("release", path as string, text as string);
			}
			put("previous", "addons/sourcemod/plugins/aot.smx", "old plugin");
			put("previous", "scripts/population/a.pop", "same");
			put("notes", "changes.md", "Short summary.\n\n- **Fixed a thing.** Text.\n");
			const result = spawnSync(
				process.execPath,
				["tools/updater.ts", "--release", join(root, "release"), "--out", join(root, "out"), "--notes", join(root, "notes/changes.md"), "--previous", join(root, "previous"), "--previous-version", "0.9.0"],
				{ cwd: join(import.meta.dir, ".."), encoding: "utf8" }
			);
			expect(result.stderr).toBe("");
			expect(result.status).toBe(0);
			const read = readLikeUpdater(readFileSync(join(root, "out/update.txt"), "utf8"));
			expect(read.get("version->latest")).toEqual([await aotVersion()]);
			expect(read.get("files->plugin")).toEqual(["Path_Mod/scripts/population/a.pop", "Path_SM/plugins/aot.smx"]);
			expect(read.get("patch->plugin")).toEqual(["Path_SM/plugins/aot.smx"]);
			expect(read.get("information->notes")?.slice(0, 2)).toEqual(["Short summary.", "Fixed a thing"]);
			expect(readFileSync(join(root, "out/plugins/aot.smx"), "utf8")).toBe("new plugin");
			expect(readFileSync(join(root, "out/scripts/population/a.pop"), "utf8")).toBe("same");
			expect(() => readFileSync(join(root, "out/cfg/sourcemod/aot.cfg"))).toThrow();
		} finally {
			rmSync(root, { force: true, recursive: true });
		}
	});
});
