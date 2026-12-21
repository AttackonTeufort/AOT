# AGENTS.md

Notes for AI coding agents working in this repo. People start with [README.md](README.md).

## Adapting maps and missions

Use the agent tools; do not edit map files or popfiles blind.

- **MCP server:** `bun tools/mcp.ts` (stdio). This repo's `.mcp.json` starts it as `aot`. Its prompts are the guides below.
- **Command line:** `bun tools/aot.ts help` lists every command; add `--json` and read the JSON. Same tools, same arguments as the MCP server.
- **Skills:** `skills/aot-add-map`, `skills/aot-add-mission`, `skills/aot-map-pack` (Agent Skills format). Read the one for your task first, or get it with `bun tools/aot.ts guide <name>`. `bun tools/aot.ts agent-setup --target <folder>` installs them in `<folder>/.claude/skills` and the server in `<folder>/.mcp.json`.

Order of work: guide, look (`map_survey`, `map_entities`, `missions_list`, `mission_survey`), change (`map_add_mission`, `map_add_spawn`, `map_add_removal`, `mission_add`, `mission_write`), check (`check`, then `host_check` on a test server).

Reading a map needs its `.bsp`: pass `maps_dir` or set `AOT_TF_MAPS` to a TF2 `tf/maps` folder. `AOT_ROOT` points the tools at a map pack instead of this checkout.

## Rules

- Every normal TF2 map already runs AOT (the default mission, robots from BLU's spawn points). Make a map file only for a mission of its own, hand-placed spawns or removals.
- Shipped map files are for maps built into TF2 and the Workshop maps on AOT's list (`site/src/data/workshop-maps.json`, checked by `bun tools/workshop-maps.ts`). A map Valve added to TF2 never goes on that list. Any other Workshop map's file goes in a map pack (`assets/_workshop-maps` keeps the old ones).
- `host_check` takes over a TF2 test server: never point it at a live server, and run `host_check --restore` if a check was cut off.
- Report what ran in the game separately from what only passed `check`.

## Build and tests

- `bun tools/ci.ts`: the whole build (compile on two SourceMod versions, line limit of 500 per file, map and mission check, tests, release zip).
- `bun test tools web`: the tools' and the web's tests. Set `AOT_TF_MAPS` to run the `.bsp` reader's tests on real maps.
- `bun run hooks` in the repo root turns on the pre-commit hook in `.githooks/` (opt-in: `bun install` does not change git's hooks path): a commit that stages a file over 500 lines is refused, with the file named (`bun tools/check-lines.ts`).
- The site and the docs: `bun install --frozen-lockfile`, `bunx tsc --noEmit` and `bun run build` in `site/` and in `docs/`.
