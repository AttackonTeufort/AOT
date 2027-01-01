// Every agent tool, in the order the command list and the MCP tool list
// show them: look first, then change, then check.

import { checkOperations } from "./ops-check";
import { mapOperations } from "./ops-maps";
import { missionOperations } from "./ops-missions";
import { setupOperations } from "./ops-setup";
import type { Operation } from "./registry";

export const operations: readonly Operation[] = [...mapOperations, ...missionOperations, ...checkOperations, ...setupOperations];

/** How many words spell the operation's MCP name, with spaces, - or _ between its parts ("maps list", "host check"); 0 when they do not. */
function wordsOfName(operation: Operation, words: readonly string[]): number {
	const most = Math.min(words.length, operation.name.split("_").length);
	for (let count = most; count > 0; count--) {
		if (words.slice(0, count).join("_").replaceAll("-", "_") === operation.name) return count;
	}
	return 0;
}

/**
 * The operation a command line names by its first words, and the words left
 * after them. An operation goes by its command and by its MCP name, so the
 * guides' tool names work here too. The longest match wins.
 */
export function findCommand(words: readonly string[]): { operation: Operation; rest: string[] } | null {
	const matches = operations
		.map((operation) => ({
			length: Math.max(operation.command.every((word, index) => words[index] === word) ? operation.command.length : 0, wordsOfName(operation, words)),
			operation,
		}))
		.filter((match) => match.length > 0)
		.sort((a, b) => b.length - a.length);
	const found = matches[0];
	return found ? { operation: found.operation, rest: words.slice(found.length) } : null;
}

/** In one paragraph, what the tools are for and the order to use them in; shown by `aot help` and sent to MCP clients. */
export const OVERVIEW = [
	"Attack on Teufort (AOT) runs Mann vs. Machine on normal TF2 maps. These tools adapt maps and missions to it.",
	"Every normal map already runs the default mission with robots from BLU's spawn points; a map gets a file (addons/sourcemod/configs/aot/maps/<map>.ini) only for a mission of its own, hand-placed robot spawns or entities to remove. A mission is a TF2 population file in scripts/population.",
	"Work in this order: read the guide for the task (guide), look (map_survey, map_entities, missions_list, mission_survey), change (map_add_mission, map_add_spawn, map_add_removal, mission_add, mission_write), then check (check, and host_check on a test server). root names the folder to work in, laid out like a server's tf/: a map pack of your own, or the AOT checkout by default.",
].join(" ");
