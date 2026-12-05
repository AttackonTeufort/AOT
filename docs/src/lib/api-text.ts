import type { OpenAPIPageData } from "fumadocs-openapi/server";

/*
 * An API reference page as plain Markdown, for llms.txt, llms-full.txt and
 * the page's "Copy Markdown" (src/app/llms*). Read from the same OpenAPI
 * file as the page, in the shape scripts/plugin-api/spec.ts writes it.
 */

type Schema = {
	$ref?: string;
	allOf?: Schema[];
	default?: unknown;
	description?: string;
	format?: string;
	properties?: Record<string, Schema>;
	required?: string[];
};

type Operation = {
	description?: string;
	operationId?: string;
	requestBody?: { content?: Record<string, { schema?: Schema }> };
	responses?: Record<string, { description?: string; content?: Record<string, { schema?: Schema }> }>;
	"x-codeSamples"?: { source?: string }[];
	"x-sourcepawn"?: { signature?: string };
};

type ApiDocument = { paths?: Record<string, Record<string, Operation>> };

/** The schema of a request or response body: there is one media type. */
function bodySchema(content: Record<string, { schema?: Schema }> | undefined): Schema | undefined {
	return content ? Object.values(content)[0]?.schema : undefined;
}

/** The SourcePawn type of a value: its format, or the enum a $ref names. */
function typeName(schema: Schema): string {
	return schema.format ?? schema.$ref?.split("/").pop() ?? schema.allOf?.map(typeName).join(" ") ?? "any";
}

function operationMarkdown(operation: Operation): string {
	const lines = [`## ${operation.operationId}`, ""];
	const signature = operation["x-sourcepawn"]?.signature;
	if (signature) lines.push("```c", signature, "```", "");
	if (operation.description) lines.push(operation.description, "");

	const args = bodySchema(operation.requestBody?.content);
	if (args?.properties) {
		lines.push("Arguments:", "");
		for (const [name, schema] of Object.entries(args.properties)) {
			const optional = args.required?.includes(name) ? "" : `, optional, default ${JSON.stringify(schema.default)}`;
			lines.push(`- \`${name}\` (\`${typeName(schema)}\`${optional}): ${schema.description ?? ""}`);
		}
		lines.push("");
	}

	const response = operation.responses?.default;
	const returned = bodySchema(response?.content);
	lines.push(`Returns${returned ? ` \`${typeName(returned)}\`` : ""}: ${response?.description ?? "Nothing."}`, "");

	const sample = operation["x-codeSamples"]?.[0]?.source;
	if (sample) lines.push("Example:", "", "```c", sample, "```", "");
	return lines.join("\n");
}

export function apiPageMarkdown(data: OpenAPIPageData): string {
	const document = data.getSchema().bundled as ApiDocument;
	const { operations = [] } = data.getOpenAPIPageProps();
	return operations
		.map(({ path, method }) => document.paths?.[path]?.[method])
		.filter((operation) => operation !== undefined)
		.map(operationMarkdown)
		.join("\n");
}
