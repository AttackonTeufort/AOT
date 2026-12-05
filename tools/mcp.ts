// The MCP server for adapting maps and missions to Attack on Teufort: the
// same tools as the command line tool (tools/aot.ts), for an agent that
// speaks the Model Context Protocol. It runs over stdio:
//
//   bun tools/mcp.ts
//
// A client starts it from its MCP settings, as this repo's .mcp.json does:
//   { "mcpServers": { "aot": { "command": "bun", "args": ["tools/mcp.ts"] } } }
// For a map pack of your own, set AOT_ROOT to the pack's folder in the
// server's env, and AOT_TF_MAPS (or AOT_SERVER) for the .bsp files;
// `bun tools/aot.ts agent-setup --target <pack>` writes that for you.
// Nothing but protocol messages goes to stdout; progress goes to stderr.

import { aotVersion } from "./aot-files";
import { McpServer } from "./agent/mcp-server";

const server = new McpServer((notice) => process.stdout.write(`${JSON.stringify(notice)}\n`), await aotVersion());

let pending = Promise.resolve();
let rest = "";
const decoder = new TextDecoder();

/** Answers one line after every line before it, so replies keep their order. */
function queue(line: string) {
	if (line.trim() === "") return;
	pending = pending.then(async () => {
		const reply = await server.handleLine(line.trim());
		if (reply !== null) process.stdout.write(`${JSON.stringify(reply)}\n`);
	});
}

for await (const chunk of Bun.stdin.stream()) {
	const lines = (rest + decoder.decode(chunk, { stream: true })).split("\n");
	rest = lines.pop() ?? "";
	lines.forEach(queue);
}
queue(rest);
await pending;
