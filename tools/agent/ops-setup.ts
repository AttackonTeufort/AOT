// The agent tool that sets up a folder for an agent: the MCP server in the
// folder's .mcp.json and the guides as skills in .claude/skills, so an agent
// opened in a map pack of its own has both without copying anything by hand.

import { existsSync } from "node:fs";
import { cp, mkdir } from "node:fs/promises";
import { join, relative, resolve } from "node:path";

import { repoRoot } from "../aot-files";
import { updateFileAtomic } from "../atomic-write";
import { isCheckout } from "./context";
import { listGuides } from "./guides";
import { type Operation, text, ToolError } from "./registry";

const MCP_FILE = ".mcp.json";
const SKILLS_TARGET = join(".claude", "skills");

type McpServerEntry = { env?: Record<string, string> } | undefined;
type McpConfig = { mcpServers?: Record<string, unknown> } & Record<string, unknown>;

/** A .mcp.json's text read, or an empty one for none. Throws on a file that is not JSON, rather than lose what it holds. */
function parseMcpConfig(path: string, content: string | null): McpConfig {
	if (content === null) return {};
	try {
		const parsed = JSON.parse(content) as unknown;
		if (parsed === null || typeof parsed !== "object" || Array.isArray(parsed)) throw new Error("not an object");
		return parsed as McpConfig;
	} catch {
		throw new ToolError(`${path} is there but is not a JSON object: fix or move it, then run this again`);
	}
}

/** The aot server's entry for a folder: the checkout runs it by its relative path, any other folder by the full one and with AOT_ROOT set. What its env holds already stays (had). */
function serverEntry(target: string, mapsDir: string, had: Record<string, string> = {}) {
	const env: Record<string, string> = { ...had };
	if (!isCheckout(target)) env.AOT_ROOT = target;
	if (mapsDir !== "") env.AOT_TF_MAPS = resolve(mapsDir);
	const script = isCheckout(target) ? "tools/mcp.ts" : join(repoRoot, "tools", "mcp.ts").replaceAll("\\", "/");
	return { args: [script], command: "bun", ...(Object.keys(env).length > 0 ? { env } : {}), type: "stdio" };
}

const agentSetup: Operation = {
	command: ["agent-setup"],
	description:
		"Sets up a folder for an AI agent: adds the aot MCP server to the folder's .mcp.json (other servers in it stay) and copies the guides into .claude/skills as skills. For a map pack, the server works on that folder (AOT_ROOT). Run it again after an AOT update to refresh the skills: settings the server has in .mcp.json stay.",
	name: "agent_setup",
	params: [
		{ description: "The folder to set up: a map pack, or the AOT checkout. Default: the environment variable AOT_ROOT, else the AOT checkout.", name: "target", type: "string" },
		{ description: "A TF2 maps folder for the server's AOT_TF_MAPS, so map_survey and map_entities need no maps_dir.", name: "maps_dir", type: "string" },
	],
	run: async (args) => {
		const target = resolve(text(args, "target") || process.env.AOT_ROOT || repoRoot);
		if (!existsSync(target)) {
			throw new ToolError(`${target} is not there: make the folder first`);
		}
		const mapsDir = text(args, "maps_dir");
		if (mapsDir !== "" && !existsSync(mapsDir)) {
			throw new ToolError(`the TF2 maps folder ${mapsDir} is not there`);
		}
		const mcpPath = join(target, MCP_FILE);
		let server = serverEntry(target, mapsDir);
		// Merged into what the file holds at the moment of writing, all at once:
		// a server another tool adds at the same time is kept, and running this
		// twice gives the same file.
		await updateFileAtomic(mcpPath, (current) => {
			const config = parseMcpConfig(mcpPath, current);
			server = serverEntry(target, mapsDir, (config.mcpServers?.aot as McpServerEntry)?.env);
			return `${JSON.stringify({ ...config, mcpServers: { ...(config.mcpServers ?? {}), aot: server } }, null, "\t")}\n`;
		});
		const skills = [];
		for (const guide of listGuides()) {
			const to = join(target, SKILLS_TARGET, guide.name);
			await mkdir(to, { recursive: true });
			await cp(join(guide.path, ".."), to, { force: true, recursive: true });
			skills.push(relative(target, to).replaceAll("\\", "/"));
		}
		if (skills.length === 0) {
			throw new ToolError(`the AOT checkout ${repoRoot} has no skills folder: it is not a whole checkout`);
		}
		return {
			mcpServer: server,
			next: "Restart the agent in that folder (or reload its MCP servers) and approve the aot server. Agents that read neither .mcp.json nor .claude/skills: point them at `bun tools/aot.ts help` and `bun tools/aot.ts guide`.",
			skills,
			target,
			written: [mcpPath, ...skills.map((skill) => join(target, skill, "SKILL.md"))],
		};
	},
	summary: "Set up a folder for an AI agent (MCP server and skills)",
	writes: true,
};

export const setupOperations: readonly Operation[] = [agentSetup];
