---
name: aot-add-mission
description: Adds or writes a mission (a TF2 Mann vs. Machine population file) for Attack on Teufort (AOT) - brings in an existing .pop or an original AOT template, writes a new one, checks it and lists it on maps. Use when asked to add, port, write, balance or fix an AOT mission, wave or popfile.
---

# Add or write an AOT mission

A mission is a normal TF2 MvM population file (`.pop`) in `scripts/population/`. Anything a Valve popfile can do, an AOT mission can do. AOT runs it on normal maps and makes the spawn points its `Where` lines name.

The tools are the `aot` MCP server's tools, or the same commands on the command line: `bun tools/aot.ts <command> --json` from the AOT checkout (`mission_survey` is `mission survey`). Read results as JSON.

## Names

- A shared template, for any map: `<tier>_<name>`, with tier `norm`, `int`, `adv` or `exp` (`adv_wormhole_wreck`).
- A mission made for one map: `<map>_<tier>_<name>` (`ctf_2fort_adv_overclock`).
- Letters, digits, `_` and `-` only.
- A map file lists a mission as `<map>_<template>`: AOT loads `<map>_<template>.pop` when it exists, else the shared `<template>.pop`. So one template serves every map; copy it for a map only when that map needs other waves.
- A file of robot templates only (no `Wave`) is a `#base` file, not a mission. Name those `robot_<name>`.

## Bring in a mission that exists

1. `missions_list` (with `originals` for the original hand-made AOT templates the repo keeps).
2. `mission_survey <name or path>`: waves, robots, Tanks, money, spawn names, `#base` files, `problems` and `notes`.
3. `mission_add <path or template>` copies it into the folder's `scripts/population`, with the `#base` files next to it that the folder and AOT lack. Give `name` when its file name has other characters.
4. List it on a map: `map_add_mission <map> <mission> [--first]` (see the aot-add-map skill).
5. `check`.

## Write a new mission

1. Start from a mission that works. `mission_survey examples/map-pack/scripts/population/norm_first_contact.pop` (the example pack's, a path in the AOT checkout) or one of the shipped ones (`int_big_apple_barricade`, the default). Read its text from `scripts/population/`.
2. Write the population file:
   - `#base robot_standard.pop` and `#base robot_giant.pop` give TF2's own robot templates; they ship with the game.
   - `WaveSchedule { StartingCurrency ... RespawnWaveTime ... Wave { ... } }`.
   - `StartWaveOutput` and `DoneOutput` (`Target wave_start_relay` / `wave_finished_relay`, `Action Trigger`) are Valve's convention for `mvm_` maps. A normal map has no entity of that name, so they do nothing there; keep them, as the shipped missions do, so the mission also works on an `mvm_` map.
   - Every `WaveSpawn` has `Where`. Use `spawnbot` unless the robots must come from a place of their own.
   - Pay out money in `TotalCurrency` so players can upgrade. The shipped missions pay 4000 to 7000 over 6 to 8 waves, about 600 to 1000 a wave, more in later waves.
   - Tanks need a route: the payload track, or one AOT builds over the navigation mesh. On a map with neither, the Tank is dropped and the wave plays without it. Keep Tanks out of a mission meant for any map.
3. `mission_write <name> --file <path>` (or `text`). It reads the mission first and writes nothing when it has a problem: unbalanced braces, no `Wave`, a `#base` a server would not find, a robot template nobody defines. Fix what it names and write again.
4. `mission_survey <name>` and read the `notes`: spawn names other than `spawnbot`, Tanks.
5. List it on a map, then `check`. `ok` must be true.
6. With a test server: `host_check --maps <map>` plays wave 1 in the game. Never point it at a live server.
7. Report the files written, the waves (robots, money, Tanks), what `check` said, and whether it ran in the game or only passed `check`.

## Things that go wrong

- A missing `#base` file crashes TF2 at the next round start, so AOT refuses such a mission and leaves the map normal. `check` and `mission_survey` name it.
- A `Template` that no `#base` file defines: the robot never comes. `mission_write` refuses it.
- A mission that sends robots to a name like `spawnbot_mission_sniper`: on a normal map that name gets a copy of the `spawnbot` points unless the map's file places it.
- A wave with no money makes later waves unwinnable.
