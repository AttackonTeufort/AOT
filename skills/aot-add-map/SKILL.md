---
name: aot-add-map
description: Adapts a TF2 map to Attack on Teufort (AOT, Mann vs. Machine on normal maps) - surveys its .bsp, gives it a mission of its own, hand-placed robot spawns or entities to remove, and checks the result. Use when asked to add, support, fix or tune a map for AOT, or when robots on a map come out in the wrong place or get stuck.
---

# Add a map to AOT

Every normal TF2 map already runs AOT with no work: the default mission, with robots from BLU's spawn points. A map gets a map file only to change that. Do the least that makes the map play well.

The tools are the `aot` MCP server's tools, or the same commands on the command line: `bun tools/aot.ts <command> --json` from the AOT checkout (`map_survey` is `map survey`). Read results as JSON.

## Before you start

- Know the folder you work in (`root`). It is laid out like a server's `tf/`. For AOT itself it is the checkout; for a map pack of your own it is the pack's folder (`AOT_ROOT`).
- The map's `.bsp` must be readable: `maps_dir` (or `AOT_TF_MAPS`) points at a TF2 `tf/maps` folder. A custom map's `.bsp` goes in the pack's `maps/` folder.
- `mvm_` maps, training maps, `itemtest` and the menu's background map are never changed by AOT. Do not make files for them.

## Steps

1. **Survey.** `map_survey <map>`. Read:
   - `problems`: must be fixed before the map can run.
   - `kind`: only `normal` maps run AOT.
   - `robotSpawns`: where the robots come out now and why (`explanation`). Check that the points sit in one of BLU's first spawn rooms, not next to RED.
   - `goal`: what the robots walk to (flag, point, cart). `nearestRedSpawn` is the distance in map units from the closest robot spawn to RED's closest spawn point; compare it across maps, and look hard at a map where it is much smaller than the rest.
   - `nav` and `notes`: a map with no `.nav` gets one made by AOT the first time it loads on an empty server. That is fine.
   - `mission`: what the map starts with now.
2. **Decide what the map needs.** Often nothing. Make a file only for one of these:
   - a mission of its own, or a different shared one: step 3;
   - robots coming out in a bad place (the wrong room, a dead end, in view of RED's spawn): step 4;
   - a door, wall or trigger that blocks the robots: step 5.
3. **Mission.** `missions_list` names what exists. `map_add_mission <map> <mission>` with `first` makes it the one the map starts with. Name it `<map>_<template>` to use `<template>.pop` (or a `<map>_<template>.pop` made for this map). A mission that does not exist yet: follow the aot-add-mission skill first. Prefer a mission that sends no Tanks on a map with no payload track.
4. **Spawns.** Find a good place with `map_entities <map> --class info_player_teamspawn` (BLU is `TeamNum` 3) or other entities near BLU's spawn. Then `map_add_spawn <map> spawnbot <x> <y> <z> [yaw]`. z is floor height. Hand-placed `spawnbot` points are used together with BLU's own points. A mission that sends robots to another name (`mission_survey` lists them in `spawnNames`) can get its own points: `map_add_spawn <map> spawnbot_giant ...`.
5. **Removals.** `map_entities <map> --class func_door` (or `func_brush`, `func_respawnroomvisualizer`, `trigger_*`) to find the name, then `map_add_removal <map> --name <targetname>` or `--class <classname>` (one exact class, without `*`). Remove as little as you can: a removed door also lets RED in.
6. **Check without a server.** `check`. `ok` must be true. Fix every problem it names. `map_show <map>` shows what the plugin reads from the file.
7. **Check in the game, when there is a test server.** `host_check --maps <map>` installs AOT and the folder on a TF2 test server that is not running, plays wave 1 and puts the server back. Never point it at a live server. If it is cut off, `host_check --restore`.
8. **Report** what you changed (the map file's path and lines), what `check` said, and whether the map ran in the game or only passed `check`. Say plainly when there was no server to try it on.

## Undo

`map_remove_line <map> --section missions|spawns|remove --key <key> [--value <value>]` takes lines back out. A file with no lines left behaves like no file. In a map pack, a map AOT ships a file for starts from a copy of that file (`copiedFrom`), since the pack's file replaces it on the server.

## Things that go wrong

- Robots stand in their spawn room: a door that only opens for BLU players, or a `func_respawnroomvisualizer`. Remove it, or place spawns outside the room.
- Giants stuck in a door: AOT shrinks them in doors already; if they still stick, place `spawnbot_giant` points outside the room.
- Robots come from a forward BLU room next to RED: place `spawnbot` points in BLU's first room.
- A mission with a missing `#base` file: AOT leaves the map a normal map. `check` names it.
