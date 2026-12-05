/*
 * Reads the plugin API out of the SourcePawn include files: every native,
 * forward and stock with its doc comment, the enums and the #define
 * constants. scripts/plugin-api.ts turns the result into the OpenAPI file
 * the API reference pages are made from, so aot.inc stays the one source.
 */

export type SymbolKind = "native" | "forward" | "stock";

export type Param = {
	name: string;
	/** The SourcePawn type without const or brackets: char, int, float, bool, AOT_Mode... */
	type: string;
	isConst: boolean;
	/** Brackets after the name: undefined for none, "" for [], "3" for [3]. */
	size?: string;
	defaultValue?: string;
	description: string;
};

export type ApiSymbol = {
	kind: SymbolKind;
	name: string;
	returnType: string;
	/** The declaration as written, without a body: `native bool AOT_IsActive();` */
	signature: string;
	description: string;
	params: Param[];
	returns?: string;
	/** The include file it comes from, e.g. aot.inc. */
	file: string;
};

export type EnumEntry = { name: string; value: number; description: string };
export type ApiEnum = { name: string; description: string; entries: EnumEntry[]; file: string };
export type ApiConstant = { name: string; value: string; description: string; file: string };

export type ParsedInclude = { symbols: ApiSymbol[]; enums: ApiEnum[]; constants: ApiConstant[] };

type DocComment = { description: string; params: Map<string, string>; returns?: string };

/** The text of a /** ... *\/ block, one paragraph per blank line, and its @param and @return tags. */
function parseDocComment(block: string): DocComment {
	const lines = block.split("\n").map((line) => line.replace(/^\s*\*\s?/, "").trimEnd());
	const paragraphs: string[][] = [[]];
	const params = new Map<string, string>();
	let returns: string | undefined;
	let tag: { kind: "param"; name: string } | { kind: "return" } | undefined;

	for (const line of lines) {
		const param = line.match(/^@param\s+(\w+)\s+(.*)$/);
		const ret = line.match(/^@return\s+(.*)$/);
		if (param) {
			tag = { kind: "param", name: param[1] };
			params.set(param[1], param[2].trim());
		} else if (ret) {
			tag = { kind: "return" };
			returns = ret[1].trim();
		} else if (tag && line.trim() !== "") {
			// A tag's text goes on over the indented lines below it.
			if (tag.kind === "param") {
				params.set(tag.name, `${params.get(tag.name)} ${line.trim()}`);
			} else {
				returns = `${returns} ${line.trim()}`;
			}
		} else if (line.trim() === "") {
			tag = undefined;
			if (paragraphs[paragraphs.length - 1].length > 0) {
				paragraphs.push([]);
			}
		} else {
			paragraphs[paragraphs.length - 1].push(line.trim());
		}
	}

	const description = paragraphs
		.filter((paragraph) => paragraph.length > 0)
		.map((paragraph) => paragraph.join(" "))
		.join("\n\n");
	return { description, params, returns };
}

/** Splits a parameter list at its top-level commas. */
function splitParams(list: string): string[] {
	const parts: string[] = [];
	let depth = 0;
	let current = "";
	for (const char of list) {
		if (char === "(" || char === "{" || char === "[") depth += 1;
		if (char === ")" || char === "}" || char === "]") depth -= 1;
		if (char === "," && depth === 0) {
			parts.push(current.trim());
			current = "";
			continue;
		}
		current += char;
	}
	if (current.trim() !== "") {
		parts.push(current.trim());
	}
	return parts;
}

function parseParam(text: string, docs: Map<string, string>, owner: string): Param {
	// Both array styles: "const char[] map" and "const float origin[3]".
	const match = text.match(/^(const\s+)?(\w+)(\[\])?\s+(\w+)\s*(?:\[(\d*)\])?\s*(?:=\s*(.+))?$/);
	if (!match) {
		throw new Error(`${owner}: cannot read the parameter "${text}"`);
	}
	const [, constWord, type, typeBrackets, name, nameSize, defaultValue] = match;
	const size = typeBrackets ? "" : nameSize;
	const description = docs.get(name);
	if (!description) {
		throw new Error(`${owner}: the parameter ${name} has no @param line in its doc comment`);
	}
	return {
		defaultValue: defaultValue?.trim(),
		description,
		isConst: Boolean(constWord),
		name,
		size,
		type,
	};
}

/** The inside of one doc comment: it may not run on past its own closing mark. */
const DOC = String.raw`\/\*\*((?:(?!\*\/)[\s\S])*)\*\/`;
const SYMBOL = new RegExp(`${DOC}\\s*(native|forward|stock)\\s+(\\w+)\\s+(\\w+)\\s*\\(([^)]*)\\)\\s*(?:;|\\{)`, "g");
const ENUM = new RegExp(`${DOC}\\s*enum\\s+(\\w+)\\s*\\{([^}]*)\\};`, "g");
const ENUM_ENTRY = /^\s*(\w+)\s*=\s*(-?\d+)\s*,?\s*(?:\/\/\s*(.*))?$/;
/** A #define with the // comment lines right above it. Include guards (_name) are left out. */
const DEFINE = /((?:^\/\/.*\n)+)#define\s+([A-Z]\w*)\s+(.+)$/gm;

/** Every API symbol, enum and constant of one include file. */
export function parseInclude(file: string, source: string): ParsedInclude {
	const text = source.replace(/\r\n/g, "\n");
	const symbols: ApiSymbol[] = [];
	for (const match of text.matchAll(SYMBOL)) {
		const [, block, kind, returnType, name, paramList] = match;
		const doc = parseDocComment(block);
		if (!doc.description) {
			throw new Error(`${file}: ${name} has no description in its doc comment`);
		}
		const written = splitParams(paramList.replace(/\s+/g, " "));
		const params = written.map((param) => parseParam(param, doc.params, name));
		if (returnType !== "void" && !doc.returns) {
			throw new Error(`${file}: ${name} returns ${returnType} but has no @return line`);
		}
		const declaration = `${kind} ${returnType} ${name}(${written.join(", ")})`;
		symbols.push({
			description: doc.description,
			file,
			kind: kind as SymbolKind,
			name,
			params,
			returnType,
			returns: returnType === "void" ? undefined : doc.returns,
			signature: kind === "stock" ? declaration : `${declaration};`,
		});
	}

	const enums: ApiEnum[] = [];
	for (const match of text.matchAll(ENUM)) {
		const [, block, name, body] = match;
		const entries = body
			.split("\n")
			.map((line) => line.match(ENUM_ENTRY))
			.filter((entry) => entry !== null)
			.map(([, entryName, value, comment]) => ({
				description: comment?.trim() ?? "",
				name: entryName,
				value: Number(value),
			}));
		enums.push({ description: parseDocComment(block).description, entries, file, name });
	}

	const constants: ApiConstant[] = [];
	for (const match of text.matchAll(DEFINE)) {
		const [, comment, name, value] = match;
		const description = comment
			.split("\n")
			.map((line) => line.replace(/^\/\/\s?/, "").trim())
			.filter(Boolean)
			.join(" ");
		constants.push({ description, file, name, value: value.trim() });
	}

	return { constants, enums, symbols };
}

/** The file's opening // comment, up to the first blank line: what the include is for. */
export function readHeaderComment(source: string): string {
	const lines = source.replace(/\r\n/g, "\n").split("\n");
	const start = lines.findIndex((line) => line.startsWith("//"));
	const out: string[] = [];
	for (const line of lines.slice(start)) {
		if (!line.startsWith("//")) break;
		const body = line.replace(/^\/\/\s?/, "");
		if (body.trim() === "") break;
		out.push(body.trim());
	}
	return out.join(" ");
}
