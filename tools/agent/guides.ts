// The step-by-step guides for agents: the skills in the repo's skills/
// folder (skills/<name>/SKILL.md, the Agent Skills format). An agent that
// has the skills installed reads them there; any other agent gets the same
// text from the guide command and the MCP server's prompts.

import { existsSync, readdirSync, readFileSync } from "node:fs";
import { join } from "node:path";

import { repoRoot } from "../aot-files";

export const SKILLS_DIR = "skills";

export type Guide = {
	/** The text under the front matter. */
	body: string;
	/** When to use it, from the front matter. */
	description: string;
	/** The skill's name, which is its folder's name. */
	name: string;
	path: string;
};

/** A SKILL.md's front matter (name and description, each on one line) and its body. Null when it has none. */
export function parseSkill(content: string): { body: string; description: string; name: string } | null {
	const match = /^---\r?\n([\s\S]*?)\r?\n---\r?\n?([\s\S]*)$/.exec(content);
	if (match === null) return null;
	const field = (key: string) => new RegExp(`^${key}:[ \\t]*(.+)$`, "m").exec(match[1] as string)?.[1]?.trim() ?? "";
	return { body: (match[2] as string).trim(), description: field("description"), name: field("name") };
}

/** Every guide of the repo, by name. */
export function listGuides(): Guide[] {
	const folder = join(repoRoot, SKILLS_DIR);
	if (!existsSync(folder)) return [];
	return readdirSync(folder, { withFileTypes: true })
		.filter((entry) => entry.isDirectory() && existsSync(join(folder, entry.name, "SKILL.md")))
		.map((entry) => {
			const path = join(folder, entry.name, "SKILL.md");
			const skill = parseSkill(readFileSync(path, "utf8"));
			return { body: skill?.body ?? "", description: skill?.description ?? "", name: entry.name, path };
		})
		.sort((a, b) => a.name.localeCompare(b.name));
}

/** A guide by its name, with or without the "aot-" its folder starts with. */
export function findGuide(topic: string): Guide | undefined {
	const wanted = topic.toLowerCase();
	return listGuides().find((guide) => guide.name === wanted || guide.name === `aot-${wanted}`);
}
