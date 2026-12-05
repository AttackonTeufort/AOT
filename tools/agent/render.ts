// A result as text a person reads in a terminal: "key: value" lines, lists
// with a dash, and long text set in under its key. Agents ask for JSON
// instead (aot ... --json).

const INDENT = "  ";
const isScalar = (value: unknown) => value === null || ["string", "number", "boolean", "undefined"].includes(typeof value);

function scalar(value: unknown): string {
	if (value === null || value === undefined) return "none";
	if (typeof value === "boolean") return value ? "yes" : "no";
	return String(value);
}

/** Text that runs over several lines, set in one step further under its key. */
function block(text: string, depth: number): string[] {
	return text.replace(/\r?\n$/, "").split(/\r?\n/).map((line) => `${INDENT.repeat(depth)}${line}`);
}

function lines(value: unknown, depth: number): string[] {
	const pad = INDENT.repeat(depth);
	if (isScalar(value)) {
		return typeof value === "string" && value.includes("\n") ? block(value, depth) : [`${pad}${scalar(value)}`];
	}
	if (Array.isArray(value)) {
		if (value.length === 0) return [`${pad}none`];
		return value.flatMap((item) => {
			const [first = "", ...rest] = lines(item, depth + 1);
			return [`${pad}- ${first.trimStart()}`, ...rest];
		});
	}
	return Object.entries(value as Record<string, unknown>).flatMap(([key, item]) => {
		if (isScalar(item) && !(typeof item === "string" && item.includes("\n"))) {
			return [`${pad}${key}: ${scalar(item)}`];
		}
		// A list of short values, such as coordinates or names, stays on its line.
		if (Array.isArray(item) && item.every(isScalar) && item.join(", ").length <= 100) {
			return [`${pad}${key}: ${item.length > 0 ? item.map(scalar).join(", ") : "none"}`];
		}
		return [`${pad}${key}:`, ...lines(item, depth + 1)];
	});
}

/** A result as text. */
export function renderText(value: unknown): string {
	return lines(value, 0).join("\n");
}
