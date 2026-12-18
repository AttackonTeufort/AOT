import type { ApiSymbol, Param } from "./parse";

/*
 * One SourcePawn example per API symbol, made from its declaration: a call
 * for a native or a stock, a handler for a forward. tools/ci.ts compiles all
 * of them (docs/scripts/plugin-api.ts --samples), so an example that stops
 * matching aot.inc fails the build.
 */

/** Example values for the const string parameters, by parameter name. */
const STRING_EXAMPLES: Record<string, string> = {
	line: "#base robot_standard.pop",
	map: "ctf_2fort",
	mapName: "ctf_2fort",
	mission: "ctf_2fort_adv_overclock",
	name: "spawnbot",
	popfile: "ctf_2fort_adv_overclock",
};

/** Buffers that hold a file path get the platform's path size, the rest a mission name's. */
const PATH_BUFFERS = new Set(["path", "loadName", "base"]);

/**
 * Symbols that only work inside a forward: their example runs in it.
 * AOT_AddSpawnPoint needs the entity list SourceMod opens only in AOT_OnMapEdit.
 */
const RUNS_IN: Record<string, string> = {
	AOT_AddSpawnPoint: "public void AOT_OnMapEdit(const char[] map)",
};

/** Results printed with %d: everything but void and bool, which reads better as an if. */
const NUMBER_RESULTS = new Set(["int", "AOT_Mode", "AOT_Objective"]);

function isOutBuffer(param: Param): boolean {
	return param.type === "char" && param.size === "" && !param.isConst;
}

function stringExample(param: Param, owner: string): string {
	const value = STRING_EXAMPLES[param.name];
	if (value === undefined) {
		throw new Error(`${owner}: no example value for the string parameter ${param.name} (scripts/plugin-api/samples.ts)`);
	}
	return JSON.stringify(value);
}

/** The lines that declare what a call needs and the argument list it passes. */
function callArguments(symbol: ApiSymbol): { setup: string[]; args: string[]; cleanup: string[] } {
	const setup: string[] = [];
	const args: string[] = [];
	const cleanup: string[] = [];
	const params = symbol.params.filter((param) => param.defaultValue === undefined);

	for (let index = 0; index < params.length; index++) {
		const param = params[index];
		if (isOutBuffer(param)) {
			const size = PATH_BUFFERS.has(param.name) ? "PLATFORM_MAX_PATH" : "AOT_MAX_MISSION";
			setup.push(`char ${param.name}[${size}];`);
			args.push(param.name);
			// The size argument that follows a buffer is always sizeof() of it.
			if (params[index + 1]?.type === "int" && params[index + 1].name === "maxlen") {
				args.push(`sizeof(${param.name})`);
				index += 1;
			}
		} else if (param.type === "char") {
			args.push(stringExample(param, symbol.name));
		} else if (param.type === "float" && param.size === "3") {
			setup.push(`float ${param.name}[3] = { -1227.5, 2196.8, -351.0 };`);
			args.push(param.name);
		} else if (param.type === "int" && param.name === "client") {
			args.push("client");
		} else if (param.type === "int") {
			args.push("0");
		} else if (param.type === "AOT_Mode") {
			args.push("AOT_Mode_Mixed");
		} else if (param.type === "StringMap") {
			setup.push(`StringMap ${param.name} = new StringMap();`);
			args.push(param.name);
			cleanup.push(`delete ${param.name};`);
		} else {
			throw new Error(`${symbol.name}: no example for a ${param.type} parameter (scripts/plugin-api/samples.ts)`);
		}
	}
	return { args, cleanup, setup };
}

/** The line that shows what a call gave back: a filled buffer, else a plain note. */
function showResult(symbol: ApiSymbol): string {
	const buffer = symbol.params.find(isOutBuffer);
	return buffer ? `PrintToServer("%s", ${buffer.name});` : `PrintToServer("${symbol.name}: yes");`;
}

function callSample(symbol: ApiSymbol): string {
	const { setup, args, cleanup } = callArguments(symbol);
	const call = `${symbol.name}(${args.join(", ")})`;
	const body = [...setup];
	if (symbol.returnType === "bool") {
		body.push(`if (${call})`, "{", `    ${showResult(symbol)}`, "}");
	} else if (NUMBER_RESULTS.has(symbol.returnType)) {
		body.push(`PrintToServer("${symbol.name}: %d", ${call});`);
	} else if (symbol.returnType === "void") {
		body.push(`${call};`);
		if (symbol.params.some(isOutBuffer)) body.push(showResult(symbol));
	} else {
		throw new Error(`${symbol.name}: no example for a ${symbol.returnType} result (scripts/plugin-api/samples.ts)`);
	}
	body.push(...cleanup);
	const head =
		RUNS_IN[symbol.name] ??
		(symbol.params.some((param) => param.name === "client") ? "void Example(int client)" : "void Example()");
	return [head, "{", ...body.map((line) => `    ${line}`), "}"].join("\n");
}

function handlerSample(symbol: ApiSymbol): string {
	const params = symbol.params
		.map((param) => {
			const constWord = param.isConst ? "const " : "";
			if (param.size === "") return `${constWord}${param.type}[] ${param.name}`;
			if (param.size) return `${constWord}${param.type} ${param.name}[${param.size}]`;
			return `${constWord}${param.type} ${param.name}`;
		})
		.join(", ");
	const body = symbol.returnType === "Action" ? ["    return Plugin_Continue;"] : ["    // Your code here."];
	return [`public ${symbol.returnType} ${symbol.name}(${params})`, "{", ...body, "}"].join("\n");
}

/** The example for one symbol, without any #include lines. */
export function sampleFor(symbol: ApiSymbol): string {
	return symbol.kind === "forward" ? handlerSample(symbol) : callSample(symbol);
}

/** Every example in one plugin, for spcomp to check. Each call sample gets a function of its own. */
export function samplesPlugin(symbols: ApiSymbol[]): string {
	const parts = ["#include <sourcemod>", "#include <aot>", ""];
	for (const symbol of symbols) {
		parts.push(`// ${symbol.name}`);
		// Each gets a public function of its own: public, so spcomp does not
		// warn that nothing calls it, and renamed, so two examples that run in
		// the same forward do not define it twice.
		const sample = sampleFor(symbol)
			.replace(/^void Example\(/, `public void Example_${symbol.name}(`)
			.replace(/^public (\w+) (AOT_On\w+)\(/, (_, type) => `public ${type} Example_${symbol.name}(`);
		parts.push(symbol.kind === "forward" ? sampleFor(symbol) : sample, "");
	}
	return parts.join("\n");
}
