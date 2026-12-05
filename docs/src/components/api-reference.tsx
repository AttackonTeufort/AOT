"use client";

import { DynamicCodeBlock } from "fumadocs-ui/components/dynamic-codeblock";
import { createOpenAPIPage } from "fumadocs-openapi/ui";
import { createCodeUsageGeneratorRegistry } from "fumadocs-openapi/requests/generators";

import { ApiText } from "./api-text";

/*
 * The body of an API reference page (lib/openapi.ts): every native, forward
 * or stock of one kind, from the OpenAPI file.
 *
 * AOT's API is SourcePawn, not HTTP, so the HTTP parts of fumadocs-openapi's
 * page are left out: no method and path bar, no "Send" playground, no curl or
 * fetch samples, no TypeScript types, no status codes or example responses.
 * Each entry shows its SourcePawn declaration (x-sourcepawn), its arguments
 * (fumadocs-openapi's schema view of the request body), its return value
 * (drawn here from the response's description) and its example
 * (x-codeSamples). The section names come from lib/api-labels.ts.
 */

type SourcePawnInfo = { kind?: string; returnType?: string; signature?: string };
type Operation = {
	operationId?: string;
	responses?: Record<string, { description?: string }>;
	"x-sourcepawn"?: SourcePawnInfo;
};

/** The return value: its SourcePawn type and what it means, or "Nothing." for void. */
function Returns({ operation }: { operation: Operation }) {
	const returnType = operation["x-sourcepawn"]?.returnType;
	const description = operation.responses?.default?.description ?? "";
	const id = `${operation.operationId?.toLowerCase() ?? "entry"}-returns`;
	return (
		<section className="aot-api-returns">
			<h3 id={id}>
				<a data-card="" href={`#${id}`}>
					Returns
				</a>
				{returnType && returnType !== "void" ? <code className="aot-api-returns__type">{returnType}</code> : null}
			</h3>
			<div className="aot-api-returns__text">
				<ApiText text={description} />
			</div>
		</section>
	);
}

export const APIReference = createOpenAPIPage({
	// Only the operation's own x-codeSamples: the SourcePawn example.
	codeUsages: createCodeUsageGeneratorRegistry(),
	content: {
		// The example only: a SourcePawn call has no example response.
		renderAPIExampleLayout(slots) {
			return slots.usageTabs;
		},
		renderOperationLayout(slots, { operation }) {
			const entry = operation as Operation;
			const sourcePawn = entry["x-sourcepawn"];
			return (
				<div className="aot-api-entry" data-kind={sourcePawn?.kind}>
					<div className="aot-api-entry__main">
						{slots.header}
						{sourcePawn?.signature ? (
							<div className="aot-api-entry__signature">
								<span className="aot-api-entry__kind">{sourcePawn.kind}</span>
								<DynamicCodeBlock code={sourcePawn.signature} lang="c" />
							</div>
						) : null}
						{slots.description}
						{slots.body}
						<Returns operation={entry} />
					</div>
					<div className="aot-api-entry__example">{slots.apiExample}</div>
				</div>
			);
		},
	},
	generateTypeScriptDefinitions: false,
	playground: { enabled: false },
});
