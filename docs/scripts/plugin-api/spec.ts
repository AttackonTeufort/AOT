import type { ApiEnum, ApiSymbol, Param, ParsedInclude } from "./parse";
import { sampleFor } from "./samples";

/*
 * The plugin API as an OpenAPI 3.1 document, for fumadocs-openapi.
 *
 * AOT has no web API: other plugins call its natives and get its forwards
 * inside the game server. The document still fits OpenAPI's shape one to one:
 * each native, stock and forward is one operation, tagged with its kind; its
 * arguments are the request body (one property per argument, in order) and
 * its return value the response. The docs page hides the HTTP parts (method,
 * path, "Send" button) and shows the SourcePawn declaration and example from
 * the x-sourcepawn and x-codeSamples fields instead.
 */

/** The media type of arguments and return values: SourcePawn values, not JSON. */
export const MEDIA_TYPE = "text/x-sourcepawn";

type Schema = Record<string, unknown>;

/** The enums a value can have, by name: the include's own and SourceMod's Action. */
type Enums = Map<string, ApiEnum>;

export const TAGS = [
	{
		description: "Functions AOT exports. Call them from your plugin while aot.smx is loaded.",
		name: "natives",
		"x-displayName": "Natives",
	},
	{
		description: "Calls AOT makes into every plugin that defines a public function of the same name.",
		name: "forwards",
		"x-displayName": "Forwards",
	},
	{
		description:
			"Helpers compiled into your plugin from the include files: they work with or without aot.smx, and on mvm_ maps too.",
		name: "stocks",
		"x-displayName": "Stocks",
	},
] as const;

const TAG_OF = { forward: "forwards", native: "natives", stock: "stocks" } as const;

/**
 * Doc comment text as Markdown: API names, cvars and file paths in code
 * spans, and any other <...> escaped so it is not read as HTML.
 */
export function toMarkdown(text: string): string {
	const code = /(\b(?:AOT|Plugin)_\w+(?:\(\))?|\baot_\w+\b|\btf_mvm_popfile\b|\bOnMapInit\b|\bEntityLump\b|\binfo_player_teamspawn\b|(?:[\w.-]+\/)+(?:[\w.<>-]+)?|<\w+>_<\w+>(?:\.pop)?|#base\b|"[\w-]+")/g;
	return text
		.split(code)
		.map((part, index) => {
			if (index % 2 === 1) return `\`${part.replace(/^"|"$/g, "")}\``;
			return part.replace(/</g, "&lt;").replace(/>/g, "&gt;");
		})
		.join("");
}

/** SourceMod's own Action enum, the return value of most forwards. */
const ACTION: ApiEnum = {
	description: "SourceMod's result of a forward.",
	entries: [
		{ description: "carry on as if the plugin did nothing.", name: "Plugin_Continue", value: 0 },
		{ description: "the plugin changed an argument; AOT uses the new value.", name: "Plugin_Changed", value: 1 },
		{ description: "the plugin handled it; AOT skips its own action.", name: "Plugin_Handled", value: 3 },
		{ description: "as Plugin_Handled, and no later plugin is called.", name: "Plugin_Stop", value: 4 },
	],
	file: "sourcemod.inc",
	name: "Action",
};

/** An enum's values as Markdown list items, one paragraph each. */
function enumValues(entry: ApiEnum): string[] {
	return entry.entries.map((value) => `- \`${value.name}\` (${value.value}): ${toMarkdown(value.description)}`);
}

function enumSchema(entry: ApiEnum): Schema {
	return {
		description: [toMarkdown(entry.description), ...enumValues(entry)].join("\n\n"),
		enum: entry.entries.map((value) => value.value),
		title: entry.name,
		type: "integer",
		"x-enum-varnames": entry.entries.map((value) => value.name),
	};
}

/** The written SourcePawn type, as in the declaration: const char[], float[3]... */
export function sourcePawnType(param: Pick<Param, "type" | "isConst" | "size">): string {
	const brackets = param.size === undefined ? "" : `[${param.size}]`;
	return `${param.isConst ? "const " : ""}${param.type}${brackets}`;
}

/** The JSON schema of one value, with its SourcePawn type as the format. */
function valueSchema(param: Pick<Param, "type" | "isConst" | "size">, enums: Enums, owner: string): Schema {
	const format = sourcePawnType(param);
	if (param.type === "char" && param.size !== undefined) return { format, type: "string" };
	if (param.type === "float" && param.size) {
		const length = Number(param.size);
		return { format, items: { type: "number" }, maxItems: length, minItems: length, type: "array" };
	}
	if (param.size !== undefined) throw new Error(`${owner}: no schema for an array of ${param.type}`);
	if (param.type === "int") return { format, type: "integer" };
	if (param.type === "float") return { format, type: "number" };
	if (param.type === "bool") return { format, type: "boolean" };
	if (param.type === "StringMap") return { format, title: "StringMap", type: "object" };
	if (enums.has(param.type)) return { $ref: `#/components/schemas/${param.type}` };
	throw new Error(`${owner}: no schema for the SourcePawn type ${param.type} (scripts/plugin-api/spec.ts)`);
}

function defaultOf(param: Param): unknown {
	if (param.defaultValue === undefined) return undefined;
	if (param.defaultValue === "true" || param.defaultValue === "false") return param.defaultValue === "true";
	const number = Number(param.defaultValue);
	return Number.isNaN(number) ? param.defaultValue : number;
}

function argumentNote(symbol: ApiSymbol, param: Param): string {
	const filled = param.type === "char" && param.size === "" && !param.isConst;
	if (symbol.kind === "forward" && filled) return " Your plugin may write to it.";
	if (filled) return " AOT writes the result into it.";
	return "";
}

function argumentsSchema(symbol: ApiSymbol, enums: Enums): Schema {
	const properties: Record<string, Schema> = {};
	for (const param of symbol.params) {
		const schema = valueSchema(param, enums, symbol.name);
		// An enum argument lists its named values, as the Returns block does.
		const named = enums.get(param.type);
		const description = [toMarkdown(`${param.description}${argumentNote(symbol, param)}`), ...(named ? enumValues(named) : [])].join("\n\n");
		const value = defaultOf(param);
		// A $ref cannot carry its own description, so it is wrapped.
		properties[param.name] = schema.$ref
			? { allOf: [schema], description, format: sourcePawnType(param), ...(value === undefined ? {} : { default: value }) }
			: { ...schema, description, ...(value === undefined ? {} : { default: value }) };
	}
	return {
		properties,
		required: symbol.params.filter((param) => param.defaultValue === undefined).map((param) => param.name),
		type: "object",
	};
}

function operationFor(symbol: ApiSymbol, enums: Enums): Schema {
	const returnSchema =
		symbol.returnType === "void"
			? undefined
			: valueSchema({ isConst: false, size: undefined, type: symbol.returnType }, enums, symbol.name);
	// An enum's values go with the return value, so the Returns block lists them.
	const returnEnum = enums.get(symbol.returnType);
	const returns =
		symbol.returnType === "void"
			? "Nothing."
			: [toMarkdown(symbol.returns ?? ""), ...(returnEnum ? enumValues(returnEnum) : [])].join("\n\n");
	return {
		description: toMarkdown(symbol.description),
		operationId: symbol.name,
		...(symbol.params.length > 0
			? {
					requestBody: {
						content: { [MEDIA_TYPE]: { schema: argumentsSchema(symbol, enums) } },
						description: symbol.kind === "forward" ? "What AOT passes to your function, in this order." : "In this order.",
						required: true,
					},
				}
			: {}),
		responses: {
			default: {
				description: returns,
				...(returnSchema ? { content: { [MEDIA_TYPE]: { schema: returnSchema } } } : {}),
			},
		},
		summary: symbol.name,
		tags: [TAG_OF[symbol.kind]],
		"x-codeSamples": [{ label: "SourcePawn", lang: "c", source: `#include <aot>\n\n${sampleFor(symbol)}` }],
		"x-sourcepawn": {
			file: `addons/sourcemod/scripting/include/${symbol.file}`,
			kind: symbol.kind,
			returnType: symbol.returnType,
			signature: symbol.signature,
		},
	};
}

export type SpecInfo = { description: string; apiLevel: string; repoUrl: string };

/** The whole document: one path per symbol, natives first, then forwards, then stocks. */
export function buildSpec(api: ParsedInclude, info: SpecInfo): Schema {
	const enums: Enums = new Map([ACTION, ...api.enums].map((entry) => [entry.name, entry]));
	const order = { forward: 1, native: 0, stock: 2 } as const;
	const symbols = [...api.symbols].sort((a, b) => order[a.kind] - order[b.kind]);
	const paths: Record<string, Schema> = {};
	for (const symbol of symbols) {
		paths[`/${symbol.name}`] = { post: operationFor(symbol, enums) };
	}
	const schemas: Record<string, Schema> = {};
	for (const entry of enums.values()) schemas[entry.name] = enumSchema(entry);

	return {
		components: { schemas },
		externalDocs: { description: "aot.inc on GitHub", url: `${info.repoUrl}/blob/master/addons/sourcemod/scripting/include/aot.inc` },
		info: {
			description: toMarkdown(info.description),
			license: { identifier: "GPL-3.0-or-later", name: "GPL-3.0-or-later" },
			title: "Attack on Teufort plugin API",
			version: `API level ${info.apiLevel}`,
		},
		openapi: "3.1.0",
		paths,
		// Nothing to sign in to: a plugin on the same server calls these.
		security: [],
		tags: TAGS,
	};
}
