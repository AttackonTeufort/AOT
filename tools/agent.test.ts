// The agent tools (tools/agent): the command line parser, the MCP server's
// protocol, and the operations themselves on a map pack in a temporary
// folder, from an empty folder to a pack that passes the check.
//
//   bun test tools

import { afterAll, beforeAll, describe, expect, test } from "bun:test";
import { existsSync } from "node:fs";
import { copyFile, mkdtemp, readdir, readFile, rm, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";

import { aotExamplePack, repoRoot } from "./aot-files";
import { type Notice, McpServer, PROTOCOL_VERSIONS, type Reply } from "./agent/mcp-server";
import { findCommand, operations } from "./agent/operations";
import { checkArgs, parseCommandLine, ToolError } from "./agent/registry";
import { addMission } from "./map-file-edit";

const operation = (name: string) => {
	const found = operations.find((entry) => entry.name === name);
	if (found === undefined) throw new Error(`no operation ${name}`);
	return found;
};

describe("the operations", () => {
	test("have unique names and commands, and MCP names in snake_case", () => {
		expect(new Set(operations.map((entry) => entry.name)).size).toBe(operations.length);
		expect(new Set(operations.map((entry) => entry.command.join(" "))).size).toBe(operations.length);
		for (const entry of operations) {
			expect(entry.name).toMatch(/^[a-z][a-z0-9_]*$/);
			expect(entry.description.length).toBeGreaterThan(40);
		}
	});

	test("findCommand takes the longest command and leaves the rest", () => {
		expect(findCommand(["map", "survey", "cp_gorge"])).toEqual({ operation: operation("map_survey"), rest: ["cp_gorge"] });
		expect(findCommand(["maps", "--all"])?.operation.name).toBe("maps_list");
		expect(findCommand(["nope"])).toBeNull();
	});

	test("findCommand takes every tool by its MCP name too, with spaces, - or _", () => {
		for (const entry of operations) {
			for (const words of [[entry.name], entry.name.split("_"), [entry.name.replaceAll("_", "-")]]) {
				expect(findCommand([...words, "--root", "x"])).toEqual({ operation: entry, rest: ["--root", "x"] });
			}
		}
	});
});

describe("parseCommandLine", () => {
	test("reads values in order, --kebab-case options, flags alone and negative numbers", () => {
		const args = parseCommandLine(operation("map_add_spawn"), ["cp_gorge", "spawnbot_giant", "-1227.5", "2196", "-350", "90", "--root=pack"]);
		expect(args).toEqual({ map: "cp_gorge", name: "spawnbot_giant", root: "pack", x: -1227.5, y: 2196, yaw: 90, z: -350 });
		expect(parseCommandLine(operation("map_add_mission"), ["cp_gorge", "int_x", "--first"]).first).toBe(true);
		expect(parseCommandLine(operation("map_entities"), ["cp_gorge", "--maps-dir", "m", "--limit", "5"])).toEqual({ limit: 5, map: "cp_gorge", maps_dir: "m" });
	});

	test("names what is wrong", () => {
		expect(() => parseCommandLine(operation("map_show"), ["cp_gorge", "--bogus", "1"])).toThrow("has no option --bogus");
		expect(() => parseCommandLine(operation("map_show"), ["cp_gorge", "extra"])).toThrow("one too many");
		expect(() => parseCommandLine(operation("map_add_spawn"), ["cp_gorge", "spawnbot", "x", "2", "3"])).toThrow("takes a number");
		expect(() => parseCommandLine(operation("map_add_spawn"), ["cp_gorge", "spawnbot"])).toThrow("needs x");
	});
});

describe("checkArgs", () => {
	test("refuses unknown arguments, wrong types and values outside the choices", () => {
		expect(() => checkArgs(operation("map_show"), { map: "a", what: 1 })).toThrow(ToolError);
		expect(() => checkArgs(operation("map_show"), { map: 3 })).toThrow("must be a string");
		expect(() => checkArgs(operation("map_remove_line"), { key: "k", map: "a", section: "nope" })).toThrow("must be one of missions, spawns, starts, remove");
		expect(checkArgs(operation("map_show"), { map: "a", root: null })).toEqual({ map: "a" });
	});
});

const rpc = (id: number, method: string, params: Record<string, unknown> = {}) => ({ id, jsonrpc: "2.0" as const, method, params });

describe("the MCP server", () => {
	const notices: Notice[] = [];
	const server = new McpServer((notice) => notices.push(notice), "test");
	const ask = async (method: string, params: Record<string, unknown> = {}) => (await server.handle(rpc(1, method, params))) as Reply;

	test("agrees on a protocol version and says what it offers", async () => {
		const reply = (await ask("initialize", { capabilities: {}, clientInfo: { name: "t", version: "1" }, protocolVersion: "2025-06-18" })).result as Record<string, unknown>;
		expect(reply.protocolVersion).toBe("2025-06-18");
		expect(reply.capabilities).toEqual({ prompts: { listChanged: false }, tools: { listChanged: false } });
		expect(String(reply.instructions)).toContain("map_survey");
		const unknown = (await ask("initialize", { protocolVersion: "1999-01-01" })).result as Record<string, unknown>;
		expect(unknown.protocolVersion).toBe(PROTOCOL_VERSIONS[0]);
	});

	test("lists every operation as a tool with its schema, and every guide as a prompt", async () => {
		const tools = ((await ask("tools/list")).result as { tools: { annotations: { readOnlyHint: boolean }; inputSchema: { required: string[] }; name: string }[] }).tools;
		expect(tools.map((tool) => tool.name)).toEqual(operations.map((entry) => entry.name));
		const survey = tools.find((tool) => tool.name === "map_survey");
		expect(survey?.inputSchema.required).toEqual(["map"]);
		expect(survey?.annotations.readOnlyHint).toBe(true);
		expect(tools.find((tool) => tool.name === "mission_write")?.annotations.readOnlyHint).toBe(false);
		const prompts = ((await ask("prompts/list")).result as { prompts: { name: string }[] }).prompts.map((prompt) => prompt.name);
		expect(prompts).toEqual(["aot-add-map", "aot-add-mission", "aot-map-pack"]);
		const prompt = (await ask("prompts/get", { name: "add-map" })).result as { messages: { content: { text: string } }[] };
		expect(prompt.messages[0]?.content.text).toContain("map_survey");
	});

	test("answers errors the JSON-RPC way, and a tool's failure as the tool's result", async () => {
		expect((await ask("nope")).error?.code).toBe(-32601);
		expect((await ask("prompts/get", { name: "nope" })).error?.code).toBe(-32602);
		expect((await server.handleLine("{oops"))?.error?.code).toBe(-32700);
		expect(await server.handle({ jsonrpc: "2.0", method: "notifications/initialized" })).toBeNull();
		const wrong = (await ask("tools/call", { arguments: { map: 5 }, name: "map_show" })).result as { content: { text: string }[]; isError: boolean };
		expect(wrong.isError).toBe(true);
		expect(wrong.content[0]?.text).toBe("map must be a string");
		expect((await ask("ping")).result).toEqual({});
	});

	test("runs over stdio with nothing but protocol messages on stdout", async () => {
		const child = Bun.spawn([process.execPath, join(repoRoot, "tools", "mcp.ts")], { stderr: "pipe", stdin: "pipe", stdout: "pipe" });
		child.stdin.write(`${JSON.stringify(rpc(1, "initialize", { protocolVersion: "2025-11-25" }))}\n`);
		child.stdin.write(`${JSON.stringify({ jsonrpc: "2.0", method: "notifications/initialized" })}\n`);
		child.stdin.write(`${JSON.stringify(rpc(2, "tools/call", { arguments: { topic: "add-mission" }, name: "guide" }))}\n`);
		child.stdin.end();
		const lines = (await new Response(child.stdout).text()).trim().split("\n").map((line) => JSON.parse(line) as Reply);
		expect(await child.exited).toBe(0);
		expect(lines.map((line) => line.id)).toEqual([1, 2]);
		expect((lines[0]?.result as { serverInfo: { name: string } }).serverInfo.name).toBe("aot");
		expect((lines[1]?.result as { structuredContent: { name: string } }).structuredContent.name).toBe("aot-add-mission");
	});
});

describe("the operations on a map pack", () => {
	let pack = "";
	const run = async (name: string, args: Record<string, unknown>) => {
		const found = operation(name);
		const root = found.params.some((param) => param.name === "root") ? { root: pack } : {};
		return found.run(checkArgs(found, { ...root, ...args }), () => {}) as Promise<Record<string, unknown>>;
	};

	beforeAll(async () => {
		pack = await mkdtemp(join(tmpdir(), "aot-agent-test-"));
	});
	afterAll(async () => {
		await rm(pack, { force: true, recursive: true });
	});

	test("mission_write writes nothing when the mission has a problem", async () => {
		await expect(run("mission_write", { name: "norm_broken", text: "#base robot_nope.pop\nWaveSchedule\n{\n\tWave\n\t{\n" })).rejects.toThrow("the mission was not written");
		expect(existsSync(join(pack, "scripts", "population", "norm_broken.pop"))).toBe(false);
	});

	test("from an empty folder to a pack that passes the check", async () => {
		const example = join(aotExamplePack, "scripts", "population", "norm_first_contact.pop");
		const written = await run("mission_write", { file: example, name: "norm_first_contact" });
		expect(written.problems).toEqual([]);
		expect(Number((written.waves as unknown[]).length)).toBeGreaterThan(0);

		const added = await run("map_add_mission", { first: true, map: "cp_gorge", mission: "cp_gorge_norm_first_contact" });
		expect(added.created).toBe(true);
		expect(added.problems).toEqual([]);
		await run("map_add_mission", { map: "cp_gorge", mission: "cp_gorge_adv_wormhole_wreck" });
		await run("map_add_spawn", { map: "cp_gorge", name: "spawnbot", x: -1227.54, y: 2196.81, z: -350.97, yaw: 90 });
		await run("map_add_removal", { class: "func_respawnroomvisualizer", map: "cp_gorge" });
		await expect(run("map_add_removal", { class: "a", map: "cp_gorge", name: "b" })).rejects.toThrow("give exactly one of name");

		const shown = await run("map_show", { map: "cp_gorge" });
		expect(shown.missions).toEqual(["cp_gorge_norm_first_contact", "cp_gorge_adv_wormhole_wreck"]);
		expect(String(shown.text)).toContain("spawnbot = -1227.54 2196.81 -350.97 90");

		const checked = await run("check", {});
		expect(checked.problems).toEqual([]);
		expect(checked.ok).toBe(true);

		const removed = await run("map_remove_line", { key: "mission", map: "cp_gorge", section: "missions", value: "cp_gorge_adv_wormhole_wreck" });
		expect(removed.removed).toBe(1);
		expect((await run("maps_list", {})).mapFiles).toHaveLength(1);
	});

	test("a map AOT ships a file for starts from that file", async () => {
		const shipped = await run("map_show", { map: "ctf_well" });
		expect(shipped.exists).toBe(false);
		expect(String(shipped.note)).toContain("AOT ships");
		await expect(run("map_remove_line", { key: "spawnbot_nope", map: "ctf_well", section: "spawns" })).rejects.toThrow("no such line");
		const added = await run("map_add_mission", { map: "ctf_well", mission: "ctf_well_norm_first_contact" });
		expect(added.created).toBe(true);
		expect(String(added.copiedFrom)).toContain("ctf_well.ini");
		expect(added.missions).toEqual([...(shipped.missions as string[]), "ctf_well_norm_first_contact"]);
		expect(added.spawns).toBe(shipped.spawns);
	});

	test("a class with * is refused: the plugin matches whole names", async () => {
		await expect(run("map_add_removal", { class: "trigger_*", map: "cp_gorge" })).rejects.toThrow("one exact class");
	});

	test("mission_write names a key without a value and a #base in a folder", async () => {
		const body = "WaveSchedule\n{\n\tWave\n\t{\n\t\tWaveSpawn\n\t\t{\n\t\t\tTotalCurrency\n\t\t}\n\t}\n}\n";
		await expect(run("mission_write", { name: "norm_novalue", text: body })).rejects.toThrow("TotalCurrency has no value");
		const based = `#base robots/nothing.pop\n${body.replace("TotalCurrency", "TotalCurrency 100")}`;
		await expect(run("mission_write", { name: "norm_folderbase", text: based })).rejects.toThrow("names a folder");
	});

	test("mission_write refuses a wave that never ends, and a template a #base with capitals does not define", async () => {
		const mission = (spawn: string) => `WaveSchedule\n{\n\tWave\n\t{\n\t\tWaveSpawn\n\t\t{\n\t\t\tName a\n\t\t\tTotalCount 1\n\t\t\tWhere spawnbot\n${spawn}\n\t\t}\n\t}\n}\n`;
		const robot = (template: string) => `\t\t\tTFBot\n\t\t\t{\n\t\t\t\tTemplate ${template}\n\t\t\t}`;
		const scout = "\t\t\tTFBot\n\t\t\t{\n\t\t\t\tClass Scout\n\t\t\t}";
		await expect(run("mission_write", { name: "norm_lock", text: mission(`\t\t\tWaitForAllDead a\n${scout}`) })).rejects.toThrow("the wave never ends");
		await expect(run("mission_write", { name: "norm_lock", text: mission(`\t\t\tSpawnCount 4\n\t\t\tMaxActive 2\n${scout}`) })).rejects.toThrow("the wave never ends");
		const population = join(pack, "scripts", "population");
		await writeFile(join(population, "Robot_Mine.pop"), "WaveSchedule\n{\n\tTemplates\n\t{\n\t\tT_Mine\n\t\t{\n\t\t\tClass Scout\n\t\t}\n\t}\n}\n");
		await expect(run("mission_write", { name: "norm_mine", text: `#base Robot_Mine.pop\n${mission(robot("T_Mien"))}` })).rejects.toThrow("robot template t_mien");
		expect((await run("mission_write", { name: "norm_mine", text: `#base Robot_Mine.pop\n${mission(robot("T_Mine"))}` })).problems).toEqual([]);
		await rm(join(population, "norm_mine.pop"));
		await rm(join(population, "Robot_Mine.pop"));
	});

	test("mission_survey takes a .pop file of the current folder by its bare name", async () => {
		const folder = await mkdtemp(join(tmpdir(), "aot-agent-here-"));
		const before = process.cwd();
		try {
			await copyFile(join(aotExamplePack, "scripts", "population", "norm_first_contact.pop"), join(folder, "here.pop"));
			process.chdir(folder);
			expect((await run("mission_survey", { mission: "here.pop" })).source).toBe("file");
		} finally {
			process.chdir(before);
			await rm(folder, { force: true, recursive: true });
		}
	});

	test("a mission moved to the front keeps its comment", () => {
		const text = "[missions]\nmission = cp_x_a\nmission = cp_x_b ; the long one\n";
		expect(addMission(text, "cp_x_b", true)).toBe("[missions]\nmission = cp_x_b ; the long one\nmission = cp_x_a\n");
	});

	test("check names a mission whose file is missing", async () => {
		await run("map_add_mission", { map: "ctf_2fort", mission: "ctf_2fort_norm_nowhere" });
		const checked = await run("check", {});
		expect(checked.ok).toBe(false);
		expect(String((checked.problems as string[]).join("\n"))).toContain("ctf_2fort");
		await run("map_remove_line", { key: "mission", map: "ctf_2fort", section: "missions" });
	});

	test("parallel map changes all land, and a retried change applies once", async () => {
		const names = Array.from({ length: 12 }, (_, index) => `spawnbot_${index}`);
		await Promise.all(names.map((name, index) => run("map_add_spawn", { map: "pl_upward", name, x: index, y: 0, z: 0 })));
		const text = String((await run("map_show", { map: "pl_upward" })).text);
		for (const name of names) {
			expect(text).toContain(`${name} = `);
		}
		const first = await run("map_add_removal", { class: "func_respawnroomvisualizer", map: "pl_upward" });
		const again = await run("map_add_removal", { class: "func_respawnroomvisualizer", map: "pl_upward" });
		expect(first.changed).toBe(true);
		expect(again.changed).toBe(false);
		expect(String(again.text).split("func_respawnroomvisualizer").length - 1).toBe(1);
	});

	test("two mission_write calls at once for a new name: one writes, the other is refused", async () => {
		const example = join(aotExamplePack, "scripts", "population", "norm_first_contact.pop");
		const results = await Promise.allSettled([run("mission_write", { file: example, name: "norm_twice" }), run("mission_write", { file: example, name: "norm_twice" })]);
		expect(results.filter((result) => result.status === "fulfilled")).toHaveLength(1);
		const refused = results.find((result) => result.status === "rejected") as PromiseRejectedResult;
		expect(String(refused.reason)).toContain("is there already");
		const population = join(pack, "scripts", "population");
		expect((await readdir(population)).filter((name) => name.startsWith("norm_twice"))).toEqual(["norm_twice.pop"]);
	});

	test("agent_setup adds the server to .mcp.json, keeps the others, and copies the skills", async () => {
		await writeFile(join(pack, ".mcp.json"), JSON.stringify({ mcpServers: { aot: { env: { AOT_SERVER: "s" } }, other: { command: "x" } } }));
		const result = await run("agent_setup", { target: pack });
		const config = JSON.parse(await readFile(join(pack, ".mcp.json"), "utf8")) as { mcpServers: Record<string, { env?: Record<string, string> }> };
		expect(Object.keys(config.mcpServers).sort()).toEqual(["aot", "other"]);
		expect(config.mcpServers.aot?.env).toEqual({ AOT_ROOT: pack, AOT_SERVER: "s" });
		expect(result.skills).toEqual([".claude/skills/aot-add-map", ".claude/skills/aot-add-mission", ".claude/skills/aot-map-pack"]);
		expect(existsSync(join(pack, ".claude", "skills", "aot-add-map", "SKILL.md"))).toBe(true);
	});
});
