/*
 * fumadocs-openapi's section names, in the words of a SourcePawn API: what
 * it calls a request body is a native's arguments, and its example request
 * the SourcePawn example. (The Returns block is drawn by
 * components/api-reference.tsx.) Given to the RootProvider in
 * app/layout.tsx; the keys are the library's own ("text(note)", see
 * fumadocs-openapi/dist/.translations).
 */
export const API_LABELS: Record<string, string> = {
	"Example Request(operation page)": "Example",
	"Example Requests(operation page)": "Example",
	"Request Body(operation page)": "Arguments",
};
