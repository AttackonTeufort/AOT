// The agent tools that say whether the work is right: the check of a folder
// without a server, the check in the game on a test server, and the guides.

import { existsSync } from "node:fs";
import { readdir } from "node:fs/promises";
import { join } from "node:path";

import { repoRoot } from "../aot-files";
import { checkDefaultMission, checkMapFiles, shippedFilesNotBuiltIn } from "../map-check";
import { missionPopfile } from "../map-files";
import { findMission, POPULATION_DIR, shippedFolders, surveyMission } from "../mission-survey";
import { isCheckout, ROOT_PARAM, rootOf } from "./context";
import { findGuide, listGuides } from "./guides";
import { type Args, flag, type Operation, text, ToolError } from "./registry";

/** Every mission file of a folder, read; and for each map, the listed missions that are only robot templates. */
async function checkMissions(root: string) {
	const folder = join(root, POPULATION_DIR);
	const names = existsSync(folder) ? (await readdir(folder)).filter((name) => name.toLowerCase().endsWith(".pop")).sort() : [];
	return names.map((name) => {
		const survey = surveyMission(join(folder, name), root);
		return { kind: survey.kind, name: survey.name, problems: survey.problems, waves: survey.waves.length };
	});
}

const check: Operation = {
	command: ["check"],
	description:
		"Checks a whole folder without a server, by the plugin's own rules: every map file (lines AOT cannot read, missions with no file or a missing #base file) and every mission file (braces, waves, #base files, robot templates). ok is true when nothing has a problem. Run it after every change and before the check in the game. On a server the same check is the admin command sm_aot_check.",
	name: "check",
	params: [ROOT_PARAM],
	run: async (args) => {
		const root = rootOf(args);
		const mapFiles = await checkMapFiles(root);
		const missions = await checkMissions(root);
		for (const file of mapFiles) {
			for (const mission of file.missions) {
				const popfile = missionPopfile(file.map, mission, shippedFolders(root));
				const found = popfile === null ? null : findMission(popfile, root);
				if (found !== null && surveyMission(found.path, root).kind === "robot templates") {
					file.problems.push(`mission ${mission} (${popfile}) has no waves: it is a file of robot templates, not a mission`);
				}
			}
		}
		const defaults = await checkDefaultMission();
		const notBuiltIn = isCheckout(root) ? (await shippedFilesNotBuiltIn()).others : [];
		const problems = [
			...defaults.problems.map((problem) => `the default mission ${defaults.mission} ${problem}`),
			...notBuiltIn.map((map) => `${map}.ini is for neither a map built into TF2 nor a Workshop map on AOT's list: put it in a map pack`),
			...mapFiles.flatMap((file) => file.problems.map((problem) => `${file.map}.ini: ${problem}`)),
			...missions.flatMap((mission) => mission.problems.map((problem) => `${mission.name}.pop: ${problem}`)),
		];
		if (mapFiles.length === 0 && missions.length === 0) {
			problems.push(`${root} has no map file and no mission: there is nothing to check`);
		}
		return { defaultMission: defaults.mission, mapFiles, missions, ok: problems.length === 0, problems, root };
	},
	summary: "Check a folder's map files and missions without a server",
	writes: false,
};

/** Runs a tool of this checkout and hands on each line it prints. Returns its exit code and the lines. */
async function runTool(script: string, argv: readonly string[], progress: (line: string) => void): Promise<{ code: number; lines: string[] }> {
	const child = Bun.spawn([process.execPath, script, ...argv], { cwd: repoRoot, stderr: "pipe", stdin: "ignore", stdout: "pipe" });
	const lines: string[] = [];
	const read = async (stream: ReadableStream<Uint8Array>) => {
		let rest = "";
		const decoder = new TextDecoder();
		for await (const chunk of stream) {
			const parts = (rest + decoder.decode(chunk, { stream: true })).split(/\r?\n/);
			rest = parts.pop() ?? "";
			for (const line of parts.filter((part) => part.trim() !== "")) {
				lines.push(line);
				progress(line);
			}
		}
		if (rest.trim() !== "") {
			lines.push(rest);
			progress(rest);
		}
	};
	await Promise.all([read(child.stdout), read(child.stderr)]);
	return { code: await child.exited, lines };
}

const hostCheck: Operation = {
	command: ["host-check"],
	description:
		"The check in the game: installs this checkout's AOT (and a map pack on top) on a TF2 test server that is not running, starts it, and for each map watches whether the mission loads, wave 1 starts and the robots leave their spawn; then puts the server's files back as they were. About 90 seconds for a map, and several minutes more for a map whose navigation mesh AOT has to make first. Never point it at a live server. restore undoes a check that was cut off.",
	name: "host_check",
	params: [
		{ description: "The TF2 dedicated server's folder (it holds srcds and tf/), with Metamod:Source and SourceMod. Default: the environment variable AOT_SERVER.", name: "server", type: "string" },
		{ description: "The maps to check, separated by commas. Default: every map whose file lists a mission.", name: "maps", type: "string" },
		{ description: "A map pack to install on top: a folder laid out like tf/. Default: the folder in root, when that is not the AOT checkout.", name: "pack", type: "string" },
		{ description: "Undo a check that was cut off, and do nothing else.", name: "restore", type: "boolean" },
		ROOT_PARAM,
	],
	run: async (args: Args, progress) => {
		const server = text(args, "server") || process.env.AOT_SERVER || "";
		if (server === "") {
			throw new ToolError("no test server: pass server (--server <srcds folder>) or set AOT_SERVER");
		}
		if (!existsSync(join(server, "tf"))) {
			throw new ToolError(`${server} has no tf/ folder: it is not a TF2 dedicated server`);
		}
		const root = rootOf(args);
		const pack = text(args, "pack") || (isCheckout(root) ? "" : root);
		const argv = ["--server", server];
		if (flag(args, "restore")) argv.push("--restore");
		if (text(args, "maps") !== "") argv.push("--maps", text(args, "maps"));
		if (pack !== "") argv.push("--pack", pack);
		const { code, lines } = await runTool("tools/host-check.ts", argv, progress);
		return { failed: lines.filter((line) => line.startsWith("FAIL")), lines, ok: code === 0, passed: lines.filter((line) => line.startsWith("pass")) };
	},
	summary: "Check maps in the game on a test server",
	writes: true,
};

const guide: Operation = {
	command: ["guide"],
	description:
		"The step-by-step guides for adapting AOT: how to add a map, how to add or write a mission, how to share both as a map pack. Without a topic it lists them. Read the guide for a task before starting it.",
	name: "guide",
	params: [{ description: "The guide's name: add-map, add-mission or map-pack.", name: "topic", positional: true, type: "string" }],
	run: async (args) => {
		const topic = text(args, "topic");
		if (topic === "") {
			return { guides: listGuides().map(({ description, name }) => ({ description, name })) };
		}
		const found = findGuide(topic);
		if (found === undefined) {
			throw new ToolError(`there is no guide ${topic}: the guides are ${listGuides().map((entry) => entry.name).join(", ")}`);
		}
		return { description: found.description, name: found.name, text: found.body };
	},
	summary: "Read a step-by-step guide",
	writes: false,
};

export const checkOperations: readonly Operation[] = [check, hostCheck, guide];
