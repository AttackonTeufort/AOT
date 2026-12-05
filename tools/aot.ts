// The command line tool for adapting maps and missions to Attack on Teufort,
// made for AI agents and usable by hand:
//
//   bun tools/aot.ts help                     every command
//   bun tools/aot.ts help map survey          one command and its options
//   bun tools/aot.ts map survey cp_gorge --maps-dir <server>/tf/maps
//   bun tools/aot.ts check --root my-pack --json
//
// --json prints the result as JSON, which is what an agent should read; the
// default is text for a terminal. Exit code 1 when a command fails or a
// check finds a problem. The same operations are the tools of the MCP server
// (tools/mcp.ts); both are generated from tools/agent/operations.ts.

import { findCommand, operations, OVERVIEW } from "./agent/operations";
import { type Operation, parseCommandLine, ToolError, usage } from "./agent/registry";
import { renderText } from "./agent/render";

function commandList(): string {
	const width = Math.max(...operations.map((operation) => operation.command.join(" ").length));
	const list = operations.map((operation) => `  ${operation.command.join(" ").padEnd(width)}  ${operation.summary}`);
	return [
		OVERVIEW,
		"",
		"Commands (bun tools/aot.ts <command>):",
		...list,
		"",
		"  help [command]  This list, or one command and its options",
		"",
		"Every command takes --json. The environment variables AOT_ROOT (the folder to work in), AOT_TF_MAPS (a TF2 maps folder) and AOT_SERVER (a test server's folder) stand in for --root, --maps-dir and --server.",
	].join("\n");
}

function commandHelp(operation: Operation): string {
	const options = operation.params.map((param) => {
		const name = param.positional ? `<${param.name}>` : `--${param.name.replaceAll("_", "-")}`;
		return `  ${name}${param.required ? "" : " (optional)"}: ${param.description}`;
	});
	return [usage(operation), "", operation.description, ...(options.length > 0 ? ["", ...options] : [])].join("\n");
}

async function main(argv: readonly string[]): Promise<number> {
	const json = argv.includes("--json");
	const words = argv.filter((word) => word !== "--json");
	const wantsHelp = words.includes("--help") || words.includes("-h");
	const asked = words.filter((word) => word !== "--help" && word !== "-h");
	if (asked.length === 0 || asked[0] === "help") {
		const found = findCommand(asked.slice(asked[0] === "help" ? 1 : 0));
		console.log(found ? commandHelp(found.operation) : commandList());
		return 0;
	}
	const found = findCommand(asked);
	if (found === null) {
		console.error(`aot has no command "${asked.join(" ")}". The commands are: ${operations.map((operation) => operation.command.join(" ")).join(", ")}`);
		return 1;
	}
	if (wantsHelp) {
		console.log(commandHelp(found.operation));
		return 0;
	}
	try {
		const args = parseCommandLine(found.operation, found.rest);
		const result = await found.operation.run(args, (line) => console.error(line));
		console.log(json ? JSON.stringify(result, null, "\t") : renderText(result));
		return (result as { ok?: boolean }).ok === false ? 1 : 0;
	} catch (error) {
		const message = error instanceof Error ? error.message : String(error);
		console.error(json ? JSON.stringify({ error: message }) : error instanceof ToolError ? message : `aot ${found.operation.command.join(" ")} failed: ${message}`);
		return 1;
	}
}

process.exitCode = await main(process.argv.slice(2));
