---
name: aot-map-pack
description: Builds, checks and shares an Attack on Teufort (AOT) map pack - a folder laid out like tf/ with map files, missions and custom maps that a server copies over tf/. Use when asked to make, check, package or install a set of AOT maps or missions outside the AOT repo, or to set up an agent to work on one.
---

# Make an AOT map pack

A map pack is a folder laid out like a server's `tf/`:

```
my-pack/
  addons/sourcemod/configs/aot/maps/<map>.ini   map files
  scripts/population/<mission>.pop              missions and their #base files
  maps/<map>.bsp, <map>.nav                     only for custom maps
```

A server installs it by copying it over `tf/`. An AOT update leaves the files AOT does not ship alone. It writes over a map file or mission of the same name as one AOT ships, so copy the pack over `tf/` again after an update. The AOT repo's `examples/map-pack` is one to copy.

The tools are the `aot` MCP server's tools, or the same commands on the command line: `bun tools/aot.ts <command> --json` from the AOT checkout. The tools that read or change the folder take `root`; point it at the pack. `map_entities` takes `maps_dir`, `agent_setup` takes `target`, and `guide` takes neither.

## Set up

1. Make the folder. Copy `examples/map-pack` in to start from the example.
2. `agent_setup --target <pack> [--maps-dir <server>/tf/maps]` (command line: `bun tools/aot.ts agent-setup --target <pack>`). It writes the pack's `.mcp.json` with the aot server working on the pack, and copies these skills into `.claude/skills`. Restart the agent in the pack's folder afterwards.

## Fill it

- Maps: the aot-add-map skill, with `root` set to the pack.
- Missions: the aot-add-mission skill, with `root` set to the pack. Missions AOT ships need no copy; list them by name.
- A custom map: put its `.bsp` (and `.nav` if it has one) in `maps/`, and point `maps_dir` at that folder to survey it. Clients download it from the server's FastDL like any custom map.
- A Workshop map: name its file after the map, without `workshop/` and its `.ugc<id>` ending.

## Check it

1. `maps_list` and `missions_list` with `root` set to the pack: what it holds.
2. `check` with `root` set to the pack. `ok` must be true. Missions AOT ships count as present.
3. With a TF2 test server that is not running: `host_check --pack <pack>` (or `root` set to the pack) installs AOT and the pack, plays wave 1 on each map whose file lists a mission, and puts the server back. `maps` limits it to some maps. Never point it at a live server.

## Share it

Zip the folder's contents (not the `.mcp.json` or `.claude` folder the setup wrote). Tell server owners to stop the server, unzip it over `tf/`, and run `sm_aot_check <map>` in the console after the next start.

## Report

The pack's path, the maps and missions in it, what `check` said, which maps ran in the game, and which only passed `check`.
