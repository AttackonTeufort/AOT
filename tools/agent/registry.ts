// What an agent tool is: one operation on AOT's maps and missions, described
// once and offered twice, as a command of the command line tool
// (tools/aot.ts) and as a tool of the MCP server (tools/mcp.ts). The
// description, the arguments and the result are the same on both sides.

export type ParamType = "string" | "number" | "boolean";

export type Param = {
	description: string;
	/** The values a string may have. */
	choices?: readonly string[];
	/** The argument's name: snake_case in JSON, --kebab-case on the command line. */
	name: string;
	/** Given without its name on the command line, in the order of the list. */
	positional?: boolean;
	required?: boolean;
	type: ParamType;
};

export type Args = Record<string, string | number | boolean | undefined>;

export type Operation = {
	/** The words of the command: ["map", "survey"] is `aot map survey`. */
	command: readonly string[];
	/** What it does and when to use it, for an agent choosing a tool. */
	description: string;
	/** The MCP tool's name: "map_survey". */
	name: string;
	params: readonly Param[];
	/** Called with lines of progress by an operation that takes minutes. */
	run: (args: Args, progress: (line: string) => void) => Promise<unknown>;
	/** One line for the command list. */
	summary: string;
	/** True when it changes files. */
	writes: boolean;
};

/** An error an operation raises for the caller to read: a wrong argument, a missing file. */
export class ToolError extends Error {}

const flagOf = (param: Param) => `--${param.name.replaceAll("_", "-")}`;

/** One value from its text on the command line. */
function fromText(param: Param, text: string): string | number | boolean {
	if (param.type === "number") {
		const parsed = Number(text);
		if (text.trim() === "" || !Number.isFinite(parsed)) {
			throw new ToolError(`${flagOf(param)} takes a number, not "${text}"`);
		}
		return parsed;
	}
	if (param.type === "boolean") {
		if (text !== "true" && text !== "false") {
			throw new ToolError(`${flagOf(param)} takes true or false, not "${text}"`);
		}
		return text === "true";
	}
	return text;
}

/** Checks arguments against an operation's list: every required one there, each of its type, none unknown. */
export function checkArgs(operation: Operation, given: Record<string, unknown>): Args {
	const args: Args = {};
	const known = new Map(operation.params.map((param) => [param.name, param]));
	for (const [name, value] of Object.entries(given)) {
		const param = known.get(name);
		if (param === undefined) {
			throw new ToolError(`${operation.name} has no argument ${name} (it takes ${[...known.keys()].join(", ") || "none"})`);
		}
		if (value === undefined || value === null) continue;
		const wrongType = typeof value !== param.type || (param.type === "number" && !Number.isFinite(value));
		if (wrongType) {
			throw new ToolError(`${name} must be a ${param.type}`);
		}
		if (param.choices && !param.choices.includes(value as string)) {
			throw new ToolError(`${name} must be one of ${param.choices.join(", ")}`);
		}
		args[name] = value as string | number | boolean;
	}
	for (const param of operation.params) {
		if (param.required && args[param.name] === undefined) {
			throw new ToolError(`${operation.name} needs ${param.name}: ${param.description}`);
		}
	}
	return args;
}

/**
 * The arguments of an operation from the words after its command: values
 * for its positional arguments in order, and --name value pairs (--name
 * alone sets a true or false argument to true). A negative number is a
 * value, not a flag.
 */
export function parseCommandLine(operation: Operation, words: readonly string[]): Args {
	const given: Record<string, unknown> = {};
	const positional = operation.params.filter((param) => param.positional);
	const byFlag = new Map(operation.params.map((param) => [flagOf(param), param]));
	let next = 0;
	for (let index = 0; index < words.length; index++) {
		const word = words[index] as string;
		if (word.startsWith("--")) {
			const [flag, inline] = word.includes("=") ? [word.slice(0, word.indexOf("=")), word.slice(word.indexOf("=") + 1)] : [word, undefined];
			const param = byFlag.get(flag);
			if (param === undefined) {
				throw new ToolError(`aot ${operation.command.join(" ")} has no option ${flag}`);
			}
			const following = words[index + 1];
			if (inline !== undefined) {
				given[param.name] = fromText(param, inline);
			} else if (param.type === "boolean" && following !== "true" && following !== "false") {
				given[param.name] = true;
			} else if (following === undefined) {
				throw new ToolError(`${flag} needs a value`);
			} else {
				given[param.name] = fromText(param, following);
				index++;
			}
			continue;
		}
		const param = positional[next++];
		if (param === undefined) {
			throw new ToolError(`aot ${operation.command.join(" ")} takes ${positional.length} ${positional.length === 1 ? "value" : "values"}; "${word}" is one too many`);
		}
		given[param.name] = fromText(param, word);
	}
	return checkArgs(operation, given);
}

/** One line on how to call an operation: aot map survey <map> [--maps-dir <text>]. */
export function usage(operation: Operation): string {
	const parts = operation.params.map((param) => {
		const shown = param.positional ? `<${param.name}>` : param.type === "boolean" ? flagOf(param) : `${flagOf(param)} <${param.type === "number" ? "number" : "text"}>`;
		return param.required ? shown : `[${shown}]`;
	});
	return ["aot", ...operation.command, ...parts].join(" ");
}

/** The JSON Schema of an operation's arguments, for the MCP tool list. */
export function inputSchema(operation: Operation): Record<string, unknown> {
	return {
		additionalProperties: false,
		properties: Object.fromEntries(
			operation.params.map((param) => [param.name, { description: param.description, type: param.type, ...(param.choices ? { enum: [...param.choices] } : {}) }])
		),
		required: operation.params.filter((param) => param.required).map((param) => param.name),
		type: "object",
	};
}

export const text = (args: Args, name: string) => (typeof args[name] === "string" ? (args[name] as string) : "");
export const flag = (args: Args, name: string) => args[name] === true;
export const amount = (args: Args, name: string, fallback: number) => (typeof args[name] === "number" ? (args[name] as number) : fallback);
