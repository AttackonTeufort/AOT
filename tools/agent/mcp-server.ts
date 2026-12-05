// The MCP server's side of the protocol (modelcontextprotocol.io), without a
// library: JSON-RPC 2.0 messages, one per line, over stdin and stdout
// (tools/mcp.ts). It offers
//   - every operation of tools/agent/operations.ts as a tool, with the same
//     description and arguments as the command line;
//   - every guide of skills/ as a prompt, so a client without the skills
//     installed still gets the step-by-step text.

import { operations, OVERVIEW } from "./operations";
import { findGuide, listGuides } from "./guides";
import { checkArgs, inputSchema, type Operation, ToolError } from "./registry";

/** The protocol versions this server speaks, newest first. */
export const PROTOCOL_VERSIONS = ["2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05"] as const;

export type Message = { id?: number | string | null; jsonrpc: "2.0"; method?: string; params?: Record<string, unknown> };
export type Reply = { error?: { code: number; message: string }; id: number | string | null; jsonrpc: "2.0"; result?: unknown };
/** A message the server sends without being asked: progress of a long tool. */
export type Notice = { jsonrpc: "2.0"; method: string; params: Record<string, unknown> };

const PARSE_ERROR = -32700;
const INVALID_REQUEST = -32600;
const METHOD_NOT_FOUND = -32601;
const INVALID_PARAMS = -32602;

class RpcError extends Error {
	constructor(
		readonly code: number,
		message: string
	) {
		super(message);
	}
}

function toolOf(operation: Operation) {
	return {
		annotations: { destructiveHint: false, idempotentHint: !operation.writes, openWorldHint: false, readOnlyHint: !operation.writes, title: operation.summary },
		description: operation.description,
		inputSchema: inputSchema(operation),
		name: operation.name,
	};
}

/** A guide as an MCP prompt: one message from the user that asks for the task with the guide's text. */
function promptOf(name: string) {
	const guide = findGuide(name);
	if (guide === undefined) {
		throw new RpcError(INVALID_PARAMS, `there is no prompt ${name}: the prompts are ${listGuides().map((entry) => entry.name).join(", ")}`);
	}
	return {
		description: guide.description,
		messages: [{ content: { text: `Follow this guide, using the aot tools.\n\n${guide.body}`, type: "text" }, role: "user" }],
	};
}

/** The text an agent reads of a tool's result: the result as JSON. */
const asContent = (value: unknown) => [{ text: JSON.stringify(value, null, "\t"), type: "text" }];

export class McpServer {
	constructor(
		private readonly send: (notice: Notice) => void,
		private readonly version: string
	) {}

	private async callTool(params: Record<string, unknown>) {
		const operation = operations.find((entry) => entry.name === params.name);
		if (operation === undefined) {
			throw new RpcError(INVALID_PARAMS, `there is no tool ${String(params.name)}`);
		}
		const token = (params._meta as { progressToken?: number | string } | undefined)?.progressToken;
		let step = 0;
		const progress = (line: string) => {
			process.stderr.write(`${line}\n`);
			if (token !== undefined) {
				this.send({ jsonrpc: "2.0", method: "notifications/progress", params: { message: line, progress: ++step, progressToken: token } });
			}
		};
		// A wrong argument or a failed operation is the tool's answer for the agent to read, not a protocol error.
		try {
			const args = checkArgs(operation, (params.arguments as Record<string, unknown> | undefined) ?? {});
			const result = await operation.run(args, progress);
			const structured = result !== null && typeof result === "object" && !Array.isArray(result);
			return { content: asContent(result), isError: false, ...(structured ? { structuredContent: result } : {}) };
		} catch (error) {
			const message = error instanceof Error ? error.message : String(error);
			return { content: [{ text: error instanceof ToolError ? message : `${operation.name} failed: ${message}`, type: "text" }], isError: true };
		}
	}

	private async answer(method: string, params: Record<string, unknown>): Promise<unknown> {
		switch (method) {
			case "initialize": {
				const asked = String(params.protocolVersion ?? "");
				return {
					capabilities: { prompts: { listChanged: false }, tools: { listChanged: false } },
					instructions: OVERVIEW,
					protocolVersion: (PROTOCOL_VERSIONS as readonly string[]).includes(asked) ? asked : PROTOCOL_VERSIONS[0],
					serverInfo: { name: "aot", title: "Attack on Teufort maps and missions", version: this.version },
				};
			}
			case "ping":
				return {};
			case "tools/list":
				return { tools: operations.map(toolOf) };
			case "tools/call":
				return this.callTool(params);
			case "prompts/list":
				return { prompts: listGuides().map(({ description, name }) => ({ description, name })) };
			case "prompts/get":
				return promptOf(String(params.name ?? ""));
			default:
				throw new RpcError(METHOD_NOT_FOUND, `the aot server has no method ${method}`);
		}
	}

	/** The reply to one message, or null for a notification, which gets none. */
	async handle(message: unknown): Promise<Reply | null> {
		const request = message as Message;
		const isObject = request !== null && typeof request === "object" && !Array.isArray(request);
		if (!isObject || request.jsonrpc !== "2.0" || typeof request.method !== "string") {
			return { error: { code: INVALID_REQUEST, message: "not a JSON-RPC 2.0 request" }, id: isObject && request.id !== undefined ? request.id : null, jsonrpc: "2.0" };
		}
		if (request.id === undefined || request.id === null) {
			return null;
		}
		try {
			return { id: request.id, jsonrpc: "2.0", result: await this.answer(request.method, request.params ?? {}) };
		} catch (error) {
			const code = error instanceof RpcError ? error.code : -32603;
			return { error: { code, message: error instanceof Error ? error.message : String(error) }, id: request.id, jsonrpc: "2.0" };
		}
	}

	/** The reply to one line of input. */
	async handleLine(line: string): Promise<Reply | null> {
		let message: unknown;
		try {
			message = JSON.parse(line);
		} catch {
			return { error: { code: PARSE_ERROR, message: "the line is not JSON" }, id: null, jsonrpc: "2.0" };
		}
		return this.handle(message);
	}
}
