import { AOT_URL } from "@web/github";
import { LATEST_RELEASE_URL } from "@web/release";

import { docsUrl, SITE_URL } from "@/lib/site";

// The words of "Onboard your agent" (aot-agent.tsx): two jobs a visitor can
// hand to their AI agent, each a prompt to copy and paste. The steps are the
// ones in the docs (docs/content/docs/install.mdx and agents.mdx); keep them
// in step with those pages.

/** The dialog's id, for the button that opens it. */
export const AGENT_DIALOG = "aot-agent";

/**
 * The agents a visitor is likely to paste a prompt into, shown on the
 * button. The marks are svgl.app's (github.com/pheralb/svgl, static/library:
 * claude-ai-icon, openai, gemini and cursor_light, as of 11 Dec 2026), kept
 * in public/assets/logos so the page never waits on another site. Each mark
 * belongs to its company.
 */
export const AGENT_LOGOS = [
	{ file: "claude", name: "Claude" },
	{ file: "openai", name: "OpenAI" },
	{ file: "gemini", name: "Gemini" },
	{ file: "cursor", name: "Cursor" },
] as const;

type AgentMode = {
	/** What the agent ends up doing, in short lines under the prompt. */
	does: string[];
	/** The guide for people who would rather do it by hand. */
	guide: { href: string; label: string };
	id: "install" | "dev";
	/** One line under the tabs. */
	lead: string;
	/** The text the visitor copies. */
	prompt: string;
	tab: string;
};

const INSTALL_GUIDE = `${SITE_URL}/docs/install`;
const AGENTS_GUIDE = `${SITE_URL}/docs/agents`;

const INSTALL_PROMPT = `Install Attack on Teufort (AOT) on my Team Fortress 2 dedicated server. AOT is one SourceMod plugin that runs Mann vs. Machine on normal TF2 maps.

1. Find the server's tf folder, the one that holds addons, cfg and maps. Ask me where the server is if you cannot find it.
2. Check that Metamod:Source and SourceMod 1.12 or newer are installed. If they are not, tell me and install them first.
3. Download the zip of the latest release from ${LATEST_RELEASE_URL} and check it against its .sha256 file. If there is no release, clone ${AOT_URL} and run "bun tools/ci.ts", which writes the same zip to dist.
4. Unzip it into tf. It adds addons/sourcemod/plugins/aot.smx, addons/sourcemod/gamedata/aot.games.txt, addons/sourcemod/translations (aot.phrases.txt, one more in each language's folder), addons/sourcemod/configs/aot (map files and missions.cfg), cfg and scripts/population. Leave my other plugins and configs alone.
5. If Stripper:Source configs change normal maps, tell me: they fight AOT's own map edits.
6. Change the map with "changelevel ctf_2fort". The server log must say "AOT: ctf_2fort loads as Mann vs. Machine".
7. Run "sm_aot_check" in the server console and fix what it reports.
8. Tell me what you changed and what the check said. To test alone I can set "tf_mvm_min_players_to_start 1", join RED and press F4.

The guide: ${INSTALL_GUIDE}`;

const DEV_PROMPT = `Set yourself up to build on Attack on Teufort (AOT), the SourceMod plugin that runs Mann vs. Machine on normal TF2 maps. I want to add maps and missions with you.

1. Clone ${AOT_URL} and install Bun (https://bun.sh) if it is missing.
2. Read AGENTS.md in the repo first, and follow it.
3. Use AOT's own tools, not blind edits. The repo's .mcp.json starts the MCP server "aot" (bun tools/mcp.ts). Without MCP, "bun tools/aot.ts help" lists the same tools; add --json to read the results.
4. Read the skill for the job before you start: skills/aot-add-map, skills/aot-add-mission or skills/aot-map-pack.
5. To read a map you need its .bsp: ask me for my TF2 tf/maps folder and pass it as maps_dir, or set AOT_TF_MAPS.
6. For a map pack of my own, run "bun tools/aot.ts agent-setup --target <pack> --maps-dir <server>/tf/maps" and work in that folder.
7. Work in this order: guide, look (map_survey, mission_survey), change, then check. "check" must say ok.
8. Never run host_check against a live server. In your report, keep what ran in the game apart from what only passed check.

Start by surveying one map I name and telling me what AOT would do with it.

The guide: ${AGENTS_GUIDE}`;

export const AGENT_MODES: AgentMode[] = [
	{
		does: [
			"Finds your server's tf folder",
			"Checks Metamod:Source and SourceMod",
			"Downloads the latest release and unzips it",
			"Loads 2Fort and reads the server log",
		],
		guide: { href: docsUrl("/docs/install"), label: "Or install it by hand" },
		id: "install",
		lead: "Your agent puts AOT on your TF2 server and checks that 2Fort loads as Mann vs. Machine.",
		prompt: INSTALL_PROMPT,
		tab: "Install for me",
	},
	{
		does: [
			"Surveys a map from its .bsp",
			"Adds missions, spawn points and removals",
			"Checks the lot by the plugin's own rules",
			"Plays wave 1 on a test server",
		],
		guide: { href: docsUrl("/docs/agents"), label: "Or set it up by hand" },
		id: "dev",
		lead: "Your agent clones the repo and gets AOT's tools, to add maps and missions with you.",
		prompt: DEV_PROMPT,
		tab: "Dev with it",
	},
];
