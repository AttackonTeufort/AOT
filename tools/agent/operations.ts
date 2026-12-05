// Every agent tool, in the order the command list and the MCP tool list
// show them: look first, then change, then check.

import { checkOperations } from "./ops-check";
import { mapOperations } from "./ops-maps";
import { missionOperations } from "./ops-missions";
import { setupOperations } from "./ops-setup";
import type { Operation } from "./registry";

export const operations: readonly Operation[] = [...mapOperations, ...missionOperations, ...checkOperations, ...setupOperations];

/** The operation a command line names by its first words, and the words left after them. The longest command wins. */
export function findCommand(words: readonly string[]): { operation: Operation; rest: string[] } | null {
	const matches = operations
		.filter((operation) => operation.command.every((word, index) => words[index] === word))
		.sort((a, b) => b.command.length - a.command.length);
	const operation = matches[0];
	return operation ? { operation, rest: words.slice(operation.command.length) } : null;
}

/** In one paragraph, what the tools are for and the order to use them in; shown by `aot help` and sent to MCP clients. */
export const OVERVIEW = [
	"Attack on Teufort (AOT) runs Mann vs. Machine on normal TF2 maps. These tools adapt maps and missions to it.",
	"Every normal map already runs the default mission with robots from BLU's spawn points; a map gets a file (addons/sourcemod/configs/aot/maps/<map>.ini) only for a mission of its own, hand-placed robot spawns or entities to remove. A mission is a TF2 population file in scripts/population.",
	"Work in this order: read the guide for the task (guide), look (map_survey, map_entities, missions_list, mission_survey), change (map_add_mission, map_add_spawn, map_add_removal, mission_add, mission_write), then check (check, and host_check on a test server). root names the folder to work in, laid out like a server's tf/: a map pack of your own, or the AOT checkout by default.",
].join(" ");
