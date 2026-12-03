# Attack on Teufort (AOT)

Mann vs. Machine on normal TF2 maps. With AOT, 2Fort, Badlands, Foundry, Viaduct, Upward or any other normal map runs as an MvM mission: robots come out of BLU's spawn, RED defends, and players buy upgrades at RED's resupply cabinets.

AOT is one SourceMod plugin, `aot.smx`. It needs no database, no web service and no other plugin.

## Requirements

- A TF2 dedicated server (Windows or Linux, 32 or 64 bit) with Metamod:Source and SourceMod 1.12 or newer (AOT edits the map's entity list in `OnMapInit`, which needs SourceMod 1.12's EntityLump).
- Only SourceMod's own extensions: SDKTools, SDKHooks, TF2 Tools and DHooks (bundled with SourceMod). No gamedata file of its own, no third-party extension.
- The map's navigation mesh (`maps/<map>.nav`). TF2 ships one for every official map; a custom map needs one (`nav_generate`), or its robots cannot walk.

## Install

Copy the release folder into your server's `tf/` folder:

```
tf/addons/sourcemod/plugins/aot.smx
tf/addons/sourcemod/configs/aot/maps/*.ini
tf/cfg/sourcemod/aot.cfg
tf/scripts/population/*.pop
```

Then change to a map whose map file lists a mission. AOT ships missions for `ctf_2fort`, `cp_badlands`, `cp_foundry`, `koth_viaduct` and `pl_upward`; [Extend AOT](#extend-aot) adds more. For example `changelevel ctf_2fort`. The server log says:

```
AOT: ctf_2fort loads as Mann vs. Machine for mission ctf_2fort_adv_overclock
AOT: ctf_2fort runs mission ctf_2fort_adv_overclock (file ctf_2fort_adv_overclock.pop)
```

Remove Stripper:Source configs that rename BLU spawn points on normal maps; AOT makes its own map edits and logs an error when `Stripper.smx` is loaded.

## Settings (cfg/sourcemod/aot.cfg)

| Cvar | Default | What it does |
| --- | --- | --- |
| `aot_enabled` | `1` | Run the maps whose map file lists a mission as MvM. Read while a map loads, so a change takes effect on the next map. |
| `aot_popfile` | `auto` | One mission for every map, also maps with no map file; `auto` runs each map's own. |
| `aot_marker_interval` | `25` | On maps with no flag (control points, King of the Hill, Payload) the robots walk to an invisible marker on a RED player; seconds before it moves to another player. |

Admin commands: `sm_aot_tank_route` shows the route a Tank takes on the current map; the commands for adding maps and missions are under [Extend AOT](#extend-aot).

TF2's own MvM settings still apply. The one most servers change: a wave starts only once `tf_mvm_min_players_to_start` players (3 by default) are on RED and ready. Set it in `server.cfg`, for example `tf_mvm_min_players_to_start 1` to let a single player start a wave.

## Humans on BLU

In `mixed` mode (the default) a player may attack with the robots instead of defending. This works on every MvM map, AOT maps and `mvm_` maps alike.

| Cvar | Default | What it does |
| --- | --- | --- |
| `aot_mode` | `mixed` | With `mixed` each human picks RED or BLU. With `defend` humans play RED only, as TF2 made MvM. A change made during a wave waits for the end of that wave, and BLU takes nobody new while a change to `defend` waits. |
| `aot_blu_humans_max` | `4` | Most humans on BLU at once. Lowered between waves, the last players who joined BLU go back to RED. |
| `aot_red_humans_min` | `1` | Humans who must stay on RED (at least 1). BLU takes a human only while RED keeps this many. When RED has fewer between waves (raised, or a RED player left), the last players who joined BLU go back to RED. |
| `aot_blu_respawn_time` | `5` | Seconds a dead BLU human waits to respawn. |

Joining: the team menu's BLU button, `jointeam blue`, or `!blu` in chat; `!red` goes back. Every player gets one chat line on how to join. When BLU is full, when RED would drop below `aot_red_humans_min`, or in `defend` mode, the player stays where they are and the chat says why.

What a BLU human does:

- spawns in BLU's spawn room, the one the robots use, and is invulnerable there and cannot attack (as robots leaving their spawn are), so nobody fights out of a room RED cannot enter;
- respawns `aot_blu_respawn_time` seconds after death (at once after joining BLU), and respawns with every BLU human when a wave begins and when RED wins one;
- buys upgrades at BLU's resupply cabinets on AOT maps (AOT gives them upgrade stations, as RED's), and anywhere in BLU's spawn room on `mvm_` maps and on AOT maps loaded in `defend` mode, which have no station on BLU's side;
- has RED's money: joining BLU gives the player what a RED player has, and every credit RED picks up is paid to BLU humans too. A lost wave takes back what RED picked up in it, from everyone, as TF2 does for RED;
- takes health kits and ammo packs, which TF2 keeps from robots;
- takes a robot's place in the wave's count of attackers, so AOT raises `tf_mvm_max_invaders` by one per BLU human, as far as the server has player slots, and gives the server its own value back when BLU has no humans or the map ends;
- stays on BLU through a wave RED wins, and comes back to BLU (with TF2's money for that point of the mission) after a wave RED loses, when TF2 moves every BLU player to spectator to reset the round.

What a BLU human cannot do:

- ready up: RED starts the wave, as in MvM, and TF2 counts BLU as always ready. F4 on BLU tells the player how many RED players are ready;
- pick up cash: it is RED's money and BLU humans already get their share;
- fight between waves: BLU humans and RED (players and buildings) cannot hurt each other then, and a control point, King of the Hill point or payload cart does not register a BLU human standing on it (TF2 lets nobody capture between waves either);
- keep buildings on another team: an Engineer's buildings are destroyed when the player leaves BLU or the server, and when the player respawns as a class that cannot build them. TF2 itself destroys every BLU building when a wave ends, a BLU human's as a robot's.

RED is never left without a defender: when the last human leaves RED during a wave (disconnects or goes to spectator), the player who joined BLU last moves to RED at once. Between waves the limits above apply.

Ammo stays infinite on BLU. TF2 never takes primary, secondary or metal ammo from MvM attackers (CTFPlayer::RemoveAmmo), and that rule follows the team, not "is a bot". Counting ammo the other way would need TF2's ammo use itself, which happens in many places (each weapon's shot and reload, flamethrower and minigun meters, building and repairing with metal) and which SourceMod ships no gamedata to hook. Guessing it from buttons and animations, as scripted reverse missions do, gets weapons wrong. Ammo packs still refill what TF2 does count (throwables, the Sandman's ball).

Missions fire `ChangeBotAttributes` at their robots, and TF2 treats every living BLU player as a robot then, which would crash the server with a human among them. AOT hooks that input (through SourceMod's own `sdktools.games` offsets, with DHooks) so it only reaches the robots. If those offsets are missing on a server, BLU stays closed to humans and the error log says why.

### The bomb and the intelligence

A BLU human carries and deploys the attackers' flag as a robot does: the bomb on `mvm_` maps, RED's intelligence on an AOT Capture the Flag map (2Fort). Maps with no carried flag (control points, King of the Hill, Payload) have nothing to carry: the robots' marker there is never picked up.

- Picking it up: during a wave, by walking over it, also when a robot dropped it. Between waves nobody on BLU picks it up, so it never waits in a player's hands for the next wave. RED players never pick up a flag in MvM (TF2 skips its own pickup rules there, so AOT keeps RED off BLU's intelligence and off their own dropped one).
- Carrier levels: the longer a BLU human carries it, the stronger they get, on TF2's own robot timers. Level 1 gives nearby BLU players (robots and humans, the carrier too) the defense buff, level 2 adds health regeneration, level 3 adds crits. Each level plays the MvM warning, RED's voice line and the level particle, and RED's HUD shows the bomb level and timer as for a robot. The timer does not run in BLU's spawn room. A giant carrier starts at the highest threat and never levels up. The levels go with the flag: dropped, captured or the wave over. Unlike a robot, a human is not made to taunt at each level.
- Walking slower with it, and no cloak, disguise or Bonk while carrying: TF2's own rules for MvM attackers.
- Deploying: walk into BLU's capture zone (the hatch on `mvm_` maps). The player stops, and after TF2's deploy delay the others see the robot deploy animation with its sound and the announcer's warning, while the player watches from the third-person camera and cannot move, jump, attack, switch weapons or taunt. When the animation ends the zone captures as for a robot: the hatch sequence on `mvm_` maps, the capture on 2Fort (RED gets TF2's money for a captured objective), then RED loses the wave (see "How a wave is won and lost").
- A deploy stops, and the player gets everything back (shown, their camera, the flag, moving and fighting), when the player leaves the zone, is pushed more than 20 units, dies, changes class or team, disconnects, loses the flag, the zone turns off, or the wave ends. A map change ends it too. Another BLU human in the zone does nothing; if the carrier dies there, anyone on BLU can pick up the dropped flag and deploy it.

Robots carry and deploy as before; nothing of this touches a bot.

AOT adds no cvar for this; it reads TF2's own MvM cvars, so a server tunes humans and robots alike. TF2 marks them as cheats (the last two also as development only), so set them with SourceMod's `sm_cvar` (it needs no `sv_cheats`). The cvars, with TF2's defaults:

| Cvar | TF2 default | What it does |
| --- | --- | --- |
| `tf_mvm_bot_flag_carrier_interval_to_1st_upgrade` | `5` | Seconds of carrying to level 1. |
| `tf_mvm_bot_flag_carrier_interval_to_2nd_upgrade` | `15` | Seconds from level 1 to level 2. |
| `tf_mvm_bot_flag_carrier_interval_to_3rd_upgrade` | `15` | Seconds from level 2 to level 3. |
| `tf_mvm_bot_flag_carrier_health_regen` | `45` | Health per second from level 2. |
| `tf_mvm_bot_flag_carrier_movement_penalty` | `0.5` | Walking speed while carrying (not for giants). |
| `tf_deploying_bomb_delay_time` | `0` | Seconds standing in the zone before the deploy animation. |
| `tf_deploying_bomb_time` | `1.9` | Seconds of the deploy animation before the capture. |

## Extend AOT

AOT is extended without changing it. A map is one file, a mission is one file, and other plugins use the API. All three survive an AOT update, and a set of them can be shared as a map pack.

| To add | You write | Where |
| --- | --- | --- |
| a map | a map file, `<map>.ini` | `addons/sourcemod/configs/aot/maps/` |
| a mission | a population file, `<name>.pop` (TF2's own MvM format) | `scripts/population/` |
| rules, votes, rotations, rewards | a SourceMod plugin on `aot.inc` | [the API](#for-plugin-authors-the-api) |

### A map file

`addons/sourcemod/configs/aot/maps/<map>.ini`, named after the map (a Workshop map without `workshop/` and its `.ugc<id>` ending). AOT ships 76 of them. A map with no file, or a file that lists no mission, stays a normal map; `mvm_` maps are never changed.

```ini
; cp_gorge.ini
[missions]
mission = cp_gorge_norm_first_contact     ; the first one: what the map starts with
mission = cp_gorge_adv_wormhole_wreck     ; more lines: missions the map can switch to

[spawns]                                  ; optional: robot spawn points placed by hand
spawnbot = -1227.54 2196.81 -350.97       ; <spawn name> = x y z
spawnbot_giant = -1100 2196 -350 90       ; or x y z yaw

[remove]                                  ; optional: entities taken off the map as it loads
name = door_lightblock                    ; by targetname
class = func_respawnroomvisualizer        ; by class
```

- `[missions]`: the first mission is loaded with the map. The others can be switched to while the map runs (`sm_aot_mission`, or a plugin's `AOT_LoadMission`), and their robot spawn names come with the map, so they keep working through round restarts. A mission named `<map>_<template>` loads `scripts/population/<map>_<template>.pop` when that file exists, otherwise the shared template `scripts/population/<template>.pop`, so one template serves every map.
- `[spawns]`: without it the robots come out of BLU's first spawn room, which suits most maps. The key is the spawn name a mission's `Where` uses. `spawnbot` points replace BLU's spawn room as the place robots come from (not on a map that has `spawnbot` points of its own). A point with another name (`spawnbot_giant`, `spawnbot_mission_sniper`, `flankers`, ...) puts the robots a mission sends to that name there; names nobody places get a copy of the `spawnbot` points.
- `[remove]`: a door that blocks the robots, a visualizer, a trigger. Only maps that load as AOT are changed.
- `;` starts a comment (also `//`, and `#` on a line of its own). A line AOT cannot read is named in SourceMod's error log when the map loads, and by `sm_aot_check`.

A mission file (and each `#base` file it names) must exist, or AOT leaves the map as a normal map: TF2 would crash on the next round start.

### A mission

A mission is a TF2 population file, the format of Valve's own MvM missions, in `scripts/population/`. Any MvM mission can be listed: AOT reads the spawn names its `Where` lines use and puts them on the map. `examples/map-pack/scripts/population/norm_first_contact.pop` is a short one to copy: two waves of TF2's stock robots.

Tanks follow the payload track on Payload maps and the navigation mesh to the objective elsewhere. TF2's own robot templates (`robot_standard.pop`, `robot_giant.pop`, `robot_gatebot.pop`) are in the game and need no copy; any other `#base` file goes in `scripts/population/` too.

### Admin commands for map and mission makers

The answers go to your console (the server console or rcon for the server).

| Command | Flag | What it does |
| --- | --- | --- |
| `sm_aot_maps` | generic | Every map file on the server and its missions. |
| `sm_aot_check [map]` | generic | What AOT reads from a map's file (this map's without a name) and every problem in it: unreadable lines, missions with missing files, a missing navigation mesh. |
| `sm_aot_missions` | generic | The missions this map can run, the file each loads, and which one runs. |
| `sm_aot_mission <name>` | changemap | Switch this map to a mission now, to try its waves. |
| `sm_aot_spawn [name] [x y z [yaw]]` | config | Save a robot spawn point to this map's file: where you stand and look, or the place you give. The name is `spawnbot` unless you give one. Used from the next time the map loads. |

Making a new map work is: add its file with one mission, change to the map, watch a wave, and if the robots need another way out, walk to a better place and run `sm_aot_spawn`.

### Map packs

A map pack is a folder laid out like `tf/`: map files, mission files, and the maps themselves if they are custom. It is installed by copying it over `tf/`. `examples/map-pack` is one: it adds `cp_gorge` with the example mission.

Check a pack before it goes on a server:

```
bun tools/check-maps.ts <pack folder>
```

It reads the pack's map files by the plugin's own rules and reports every line the plugin would refuse and every mission whose file, or one of its `#base` files, is missing (missions AOT ships count as present). `bun tools/check-maps.ts` alone checks AOT's own map files; the build runs both. To see a pack run, see [Check it on a server](#check-it-on-a-server).

What AOT does on an AOT map:

- while the map loads: adds the MvM game logic, robot spawn points for every spawn name the mission uses, a few points for each spawn name the other mission files in `scripts/population` use (up to 32 names, `mvm_` files left out), and an upgrade station on every RED resupply cabinet (and on BLU's when `aot_mode` lets humans play BLU). Spawn points made after the load do not survive a lost wave, so a mission switched to later finds its spawn names already on the map. Each map also gets 8 slots of spare points (`aot_spare`): a later mission that needs a name the map has not got gives a slot that name, and the slot gets it back each time a round restart makes the map's entities again (fixes the old "Random map load fails" bug, titan.tf #73);
- loads the mission once the server configs have run;
- switches robot spawn points back on when a stage map turns them off;
- shrinks a giant that cannot get through a spawn room door, and gives it its size back outside;
- removes a robot that stood in its spawn room for a minute, so the wave can end;
- leads the robots with a marker on maps with no flag;
- builds a route for Tanks (the payload track, or the navigation mesh to the objective).

## How a wave is won and lost

RED wins a wave as in MvM, by destroying every robot of it; winning the last wave ends the mission (TF2's own mission complete). RED loses a wave when the attackers complete the map's objective. Robots and BLU humans are both attackers, and every way of completing it ends the wave the same way: BLU wins the round, TF2 restarts it and the wave starts over, as when a robot deploys the bomb.

| Map kind | The attackers' objective |
| --- | --- |
| Capture the Flag (2Fort) | Carry RED's intelligence into BLU's capture zone. A robot deploys it as it deploys a bomb, and so does a BLU human. |
| Control points (Badlands, Foundry) | Capture RED's last point, at RED's end of the chain (the point the HUD marks with RED's base icon). The points before it are steps on the way. |
| King of the Hill (Viaduct) | Own the hill until BLU's King of the Hill clock runs out (the map's own length, 180 seconds on Viaduct). While anybody is capturing the hill the clock waits at zero, as in TF2's overtime; RED taking the hill back stops it. |
| Payload (Upward) | Push the cart to the end of its track. |
| A Tank, on any AOT map | Reach the end of its route and deploy its bomb. |
| `mvm_` maps | Deploy the bomb in the hatch. These maps end the round themselves and keep all their own rules. |

A normal map's own ways to end a round are off on an AOT map, so the objective above is the only one: no team wins by owning every point, the map's round timers stop once their setup time is over, RED's King of the Hill clock is off, the map's `game_round_win` entities are removed, and flag captures never reach `tf_flag_caps_per_round` (they are set back to zero after each capture and at each wave start).

Each wave starts from the map's own layout:

- control points go back to the owners the map gives them at every wave start and end, and RED cannot capture the points BLU owns when the round starts (BLU's half of Badlands);
- the hill belongs to nobody at a wave start, is locked for the map's unlock time (30 seconds on Viaduct), and both clocks are full and paused; a won wave stops the clocks;
- a payload cart stays where it is after a won wave. Its checkpoints move spawn rooms and open doors and fire only once, so after a lost wave the round restart (as in MvM) makes the cart, its track and its checkpoints again and the next try starts at the beginning of the track;
- completing the objective between waves, or a second time in a wave already lost, changes nothing.

## For plugin authors: the API

`scripting/include/aot.inc` (shared library `aot`). To use AOT only when it is loaded:

```sourcepawn
#undef REQUIRE_PLUGIN
#include <aot>
```

`scripting/examples/aot_missions_menu.sp` is a small plugin on this API: a menu of the missions the current map lists, and an admin switches to one.

Natives:

- `bool AOT_IsActive()`: the current map runs as AOT.
- `bool AOT_IsAotMap(const char[] map)`: a map would run as AOT with the current settings.
- `int AOT_GetMapMissionCount(const char[] map)` and `bool AOT_GetMapMission(const char[] map, int index, char[] buffer, int maxlen)`: the missions a map's file lists, the start mission first. The map does not have to be the current one, so a vote or a rotation can be built before it loads.
- `bool AOT_GetMission(char[] buffer, int maxlen)`: the current map's mission.
- `bool AOT_LoadMission(const char[] popfile)`: switch the current AOT map to another mission (files checked, spawn points added first).
- `AOT_Mode AOT_GetMode()` and `void AOT_SetMode(AOT_Mode mode)`: who the humans play, `AOT_Mode_Defend` or `AOT_Mode_Mixed` (cvar `aot_mode`). A change asked for during a wave is applied when the wave ends.
- `bool AOT_IsBluHuman(int client)`: a human playing on BLU, attacking with the robots.
- `bool AOT_IsMissionBot(int client)`: a bot the mission spawned (a robot), on either team.

Forwards:

- `Action AOT_OnPlanMission(const char[] map, char[] popfile, int maxlen)`: while a map loads, name a mission you will switch it to later, so its spawn points come with the map. A map with no mission of its own runs the one you name, so a plugin can also turn maps into AOT maps by itself.
- `void AOT_OnMapEdit(const char[] map)`: while an AOT map loads, after the removals of its map file and before the robot spawns are placed. The map's entity list is open: edit it with SourceMod's `EntityLump`, or place robot spawn points with the stock `AOT_AddSpawnPoint(const char[] name, const float origin[3], float yaw = 0.0)`.
- `void AOT_OnMissionLoaded(const char[] map, const char[] popfile)`: after AOT loaded a mission.
- `Action AOT_OnRobotMarker()`: return `Plugin_Handled` to lead the robots your own way.
- `void AOT_OnTrace(const char[] kind, const char[] detail)`: one line per moment an automated test checks.
- `void AOT_OnModeChanged(AOT_Mode oldMode, AOT_Mode newMode)`: the mode in play changed.

Waves are TF2's own: hook its game events (`mvm_begin_wave`, `mvm_wave_complete`, `mvm_wave_failed`, `mvm_mission_complete`) as on an `mvm_` map.

`aot_popfiles.inc` (included by `aot.inc`) has the mission file checks as stocks: `AOT_IsSafePopfile`, `AOT_FormatPopfilePath`, `AOT_GetPopfileLoadName`, `AOT_ReadPopfileBase`, `AOT_ArePopfileBasesPresent`, `AOT_CollectSpawnNames`, and `AOT_POPFILE_BASE_DEPTH`.

## Build from source

With only SourceMod's compiler:

```
cd addons/sourcemod/scripting
spcomp aot.sp -i include -i <sourcemod>/scripting/include -o aot.smx
```

With [Bun](https://bun.sh), one command downloads the SourceMod compilers AOT supports (1.12 and 1.13), builds AOT, the example plugin and the test plugin with each (warnings fail the build), checks the line limit and every map file, and writes the release zip to `dist/`:

```
bun tools/ci.ts
```

The repo is laid out like a server's `tf/` folder, so a checkout can also be copied straight onto a server once `aot.smx` is built. `assets/_popfiles/popfiles` holds the original hand-made AOT mission templates; `bun tools/generate-popfiles.ts` copies them into `scripts/population` for a server that wants all of them.

Releases are made by pushing a tag `v<AOT_VERSION>` (the version in `aot.sp`); `.github/workflows/release.yml` builds and publishes the zip.

## Check it on a server

A build shows that AOT compiles. That a wave really runs is shown in the game, on a TF2 dedicated server with Metamod:Source and SourceMod (a test server, stopped, not a live one):

```
bun tools/host-check.ts --server <srcds folder>
```

It builds this checkout (or takes `--release <zip or folder>`), moves the server's own plugins aside so AOT runs alone, starts the server and goes through every map whose map file lists a mission (or `--maps ctf_2fort,pl_upward`). `--pack <folder>` installs a map pack on top and checks its maps too, for example `--pack examples/map-pack`. On each map a small test plugin, written against the public API only (`scripting/tests/aot_host_check.sp`), puts one stand-in player on RED, readies up and watches wave 1:

```
pass  ctf_2fort: mission ctf_2fort_adv_overclock, wave 1 started, 6 of 6 robots left their spawn (farthest 2964 units)
pass  ctf_2fort, map file and API: 1 listed, sm_aot_check ok, a plugin's spawn point kept, sm_aot_spawn saved
```

The second line is the same plugin using what [Extend AOT](#extend-aot) describes: it reads the map's missions through the API, adds a spawn point in `AOT_OnMapEdit` and looks for it on the map after the wave started, runs the admin commands, and on a map that lists a second mission switches to it and reads from TF2 which file runs.

A map fails when its mission did not load, wave 1 did not start, no robot left its spawn, one of those extension points did not work, the server stopped, or AOT wrote to SourceMod's error log. Afterwards the server's files are back as they were; `--restore` does that for a check that was cut off. `--with-plugins` keeps the server's plugins loaded, to check AOT next to them. A map takes about 90 seconds.

The check starts the server with `sv_lan 1` and without hibernation. Tried on Windows (64-bit, SourceMod 1.13); on Linux it starts `srcds_run_64` or `srcds_run`.

## The website

The landing page and the docs live in this repo too, so the site always matches the plugin it describes:

- `site/`: the landing page (a static Next.js app). `bun run dev` in `site/` serves it on port 3310. Its mission numbers are read from this repo's own map files and missions at build time.
- `docs/`: the docs (Fumadocs), served under `/docs`.

One command builds both into `dist/web`, ready for any static host, with the landing page at `/` and the docs at `/docs/`:

```
bun tools/web.ts
```

## Built on AOT

Renown runs AOT as its Missions and Expedition game mode. It uses this repo as is, through the API above, and adds its matchmaking, progression and contracts on top.

## License

GNU General Public License v3.0 or later (`LICENSE`), as SourceMod plugins are. You may host, change and share AOT; a changed version you share stays under the same license, with its source.
