// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _aot_included
    #endinput
#endif
#define _aot_included

// Attack on Teufort (aot.smx): Mann vs. Machine on normal TF2 maps.
//
// Other plugins talk to AOT through this file. AOT registers the shared
// library "aot". To use AOT only when it is there:
//
//     #undef REQUIRE_PLUGIN
//     #include <aot>
//
// and check LibraryExists("aot") before calling a native. Without the
// #undef, a plugin that includes this file does not load unless aot.smx is
// loaded.
//
// Words used below:
//   AOT map  a map that is not an mvm_ map, with aot_enabled 1, that has a
//            mission: the aot_popfile override, the first one its map file
//            lists, one a plugin names in AOT_OnPlanMission, or
//            aot_default_mission, which every other playable map runs.
//   map file addons/sourcemod/configs/aot/maps/<map>.ini: the missions the
//            map can run, robot spawn points placed by hand and entities to
//            take off the map. One file per map; a map with none runs
//            aot_default_mission.
//   mission  the name a mission is known by, usually <map>_<template>. Its
//            file is scripts/population/<mission>.pop or, when that file is
//            missing, the shared template scripts/population/<template>.pop
//            (see aot_popfiles.inc).
//   catalogue addons/sourcemod/configs/aot/missions.cfg: every mission the
//            server can run on a normal map, AOT's own and TF2's, with its
//            label, tier and size. A map can run the missions its map file
//            lists and every catalogue mission made for all maps or for it.

#include <aot_popfiles>

// The level of this API. It goes up by one whenever natives or forwards are
// added, so a plugin can build against an older and a newer AOT:
//     #if defined AOT_API_LEVEL && AOT_API_LEVEL >= 2
// (the first API had no level). A plugin built against a newer AOT than the
// server runs checks a native before it calls it:
//     GetFeatureStatus(FeatureType_Native, "AOT_GetMapMission") == FeatureStatus_Available
//   2  map files: AOT_GetMapMissionCount, AOT_GetMapMission, AOT_OnMapEdit,
//      AOT_AddSpawnPoint.
//   3  the mission catalogue: AOT_GetCatalogCount, AOT_GetCatalogMission,
//      AOT_GetCatalogLabel, AOT_GetCatalogTier, AOT_GetCatalogSource,
//      AOT_GetCatalogMap, AOT_GetCatalogWaves, AOT_GetCatalogRobots,
//      AOT_GetCatalogTanks, AOT_FindCatalogMission, AOT_IsMissionOnMap.
//   4  AOT_RestartWave.
//   5  the map's objective: AOT_GetObjective, AOT_OnObjectiveChanged.
#define AOT_API_LEVEL 5

// Longest mission name AOT keeps.
#define AOT_MAX_MISSION 96

// The Hammer ID of every spawn point AOT_AddSpawnPoint places. AOT knows a
// placed point by it and does not take it for one of BLU's own spawn rooms,
// which it would turn into robot spawns.
#define AOT_PLACED_SPAWN_ID 2100007299

/**
 * Whether the current map runs as AOT: it was turned into Mann vs. Machine
 * while it loaded and it has a mission. True from the moment the map loads
 * (OnMapInit), also before the mission file itself is loaded.
 *
 * @return          True on an AOT map.
 */
native bool AOT_IsActive();

/**
 * Whether a map would run as AOT with the current settings: aot_enabled is 1,
 * the map is not an mvm_ map, and its map file, the aot_popfile override or
 * aot_default_mission names a mission for it. With aot_default_mission set
 * (the default) that is every playable map; AOT_GetMapMissionCount tells the
 * maps whose file lists a mission of their own. Missions that only a plugin
 * names in AOT_OnPlanMission are not counted.
 *
 * @param map       Map name, for example "ctf_2fort".
 * @return          True when the map has an AOT mission.
 */
native bool AOT_IsAotMap(const char[] map);

/**
 * The mission of the current map, by its mission name (not the file name of
 * a shared template). Also the one somebody else started with tf_mvm_popfile
 * on the server console; AOT_OnMissionLoaded is not fired for that one.
 *
 * @param buffer    Buffer for the mission name.
 * @param maxlen    Size of the buffer.
 * @return          False when the map is not an AOT map; the buffer is then empty.
 */
native bool AOT_GetMission(char[] buffer, int maxlen);

/**
 * Switches the current AOT map to another mission. AOT checks that the file
 * and all of its #base files exist (a missing one would crash the server on
 * the next round start), adds the spawn points the mission names, then loads
 * it with tf_mvm_popfile. AOT_OnMissionLoaded follows.
 *
 * @param popfile   Mission name, for example "ctf_2fort_adv_overclock".
 * @return          False when this is not an AOT map, the name is unsafe or
 *                  the mission is incomplete; the running mission then stays.
 */
native bool AOT_LoadMission(const char[] popfile);

/**
 * Fails the running wave, so the same wave starts again from its checkpoint:
 * the round restarts with the map reset, and the credits and upgrades go back
 * to what they were when the wave before it was won. TF2 fires
 * mvm_wave_failed. It is a lost wave whichever side the humans play; as in
 * every lost wave, teamplay_round_win names BLU. For a vote to restart the
 * wave, for example. The admin command sm_aot_restart_wave does the same.
 *
 * @return          False when this is not an AOT map, no wave is running or
 *                  the running one is already lost or won; nothing happens then.
 */
native bool AOT_RestartWave();

/**
 * How many missions a map's file lists ([missions] in
 * configs/aot/maps/<map>.ini). The map does not have to be the current one,
 * so a vote or a rotation can be built before the map loads. The aot_popfile
 * override and missions a plugin plans are not counted.
 *
 * @param map       Map name, for example "ctf_2fort".
 * @return          Number of missions; 0 for a map with no file or no mission.
 */
native int AOT_GetMapMissionCount(const char[] map);

/**
 * One of the missions a map's file lists, in the file's order. Any of them
 * can be given to AOT_LoadMission while the map runs. The map starts with
 * index 0 only when its file says "fixed = yes" or aot_default_mission is not
 * "random"; else with a random mission.
 *
 * @param map       Map name.
 * @param index     From 0 to AOT_GetMapMissionCount(map) - 1.
 * @param buffer    Buffer for the mission name.
 * @param maxlen    Size of the buffer.
 * @return          False when the map has no mission at that index; the buffer is then empty.
 */
native bool AOT_GetMapMission(const char[] map, int index, char[] buffer, int maxlen);

/**
 * How many missions the catalogue lists (configs/aot/missions.cfg). AOT reads
 * the file again at a new map when it changed, so an index is good until the
 * map changes. The catalogue comes sorted by tier, then label.
 *
 * @return          Number of catalogue missions; 0 when the file is missing.
 */
native int AOT_GetCatalogCount();

/**
 * The mission name of a catalogue entry: what AOT_LoadMission takes.
 *
 * @param index     From 0 to AOT_GetCatalogCount() - 1.
 * @param buffer    Buffer for the mission name.
 * @param maxlen    Size of the buffer.
 * @return          False when there is no entry at that index; the buffer is then empty.
 */
native bool AOT_GetCatalogMission(int index, char[] buffer, int maxlen);

/**
 * The name a menu shows for a catalogue entry, for example "Big Apple
 * Barricade".
 *
 * @param index     From 0 to AOT_GetCatalogCount() - 1.
 * @param buffer    Buffer for the label.
 * @param maxlen    Size of the buffer.
 * @return          False when there is no entry at that index; the buffer is then empty.
 */
native bool AOT_GetCatalogLabel(int index, char[] buffer, int maxlen);

/**
 * The tier of a catalogue entry: "norm", "int", "adv", "exp", "666", or ""
 * for a mission with none.
 *
 * @param index     From 0 to AOT_GetCatalogCount() - 1.
 * @param buffer    Buffer for the tier.
 * @param maxlen    Size of the buffer.
 * @return          False when there is no entry at that index; the buffer is then empty.
 */
native bool AOT_GetCatalogTier(int index, char[] buffer, int maxlen);

/**
 * Where a catalogue mission comes from: "aot" for AOT's own, "tf2" for one
 * of TF2's MvM missions (mvm_*.pop), which AOT adapts to a normal map.
 *
 * @param index     From 0 to AOT_GetCatalogCount() - 1.
 * @param buffer    Buffer for the source.
 * @param maxlen    Size of the buffer.
 * @return          False when there is no entry at that index; the buffer is then empty.
 */
native bool AOT_GetCatalogSource(int index, char[] buffer, int maxlen);

/**
 * The one map a catalogue mission was made for, or "" for a mission every map
 * can run.
 *
 * @param index     From 0 to AOT_GetCatalogCount() - 1.
 * @param buffer    Buffer for the map name.
 * @param maxlen    Size of the buffer.
 * @return          False when there is no entry at that index; the buffer is then empty.
 */
native bool AOT_GetCatalogMap(int index, char[] buffer, int maxlen);

/**
 * How many waves a catalogue mission has.
 *
 * @param index     From 0 to AOT_GetCatalogCount() - 1.
 * @return          Number of waves, 0 when unknown, -1 when there is no entry at that index.
 */
native int AOT_GetCatalogWaves(int index);

/**
 * How many robots a catalogue mission sends over all its waves.
 *
 * @param index     From 0 to AOT_GetCatalogCount() - 1.
 * @return          Number of robots, 0 when unknown, -1 when there is no entry at that index.
 */
native int AOT_GetCatalogRobots(int index);

/**
 * How many Tanks a catalogue mission sends over all its waves. AOT runs Tanks
 * on payload maps only and removes them elsewhere.
 *
 * @param index     From 0 to AOT_GetCatalogCount() - 1.
 * @return          Number of Tanks, -1 when there is no entry at that index.
 */
native int AOT_GetCatalogTanks(int index);

/**
 * The catalogue index of a mission, by its mission name (any case).
 *
 * @param mission   Mission name, for example "int_big_apple_barricade".
 * @return          Its index, or -1 when the catalogue does not list it.
 */
native int AOT_FindCatalogMission(const char[] mission);

/**
 * Whether a map can run a mission: one its map file lists, a catalogue
 * mission made for every map or for this one, or "<map>_<template>" of such
 * a template. The map does not have to be the current one.
 *
 * @param mission   Mission name.
 * @param map       Map name, for example "ctf_2fort".
 * @return          True when the map can run it; always false on mvm_ maps.
 */
native bool AOT_IsMissionOnMap(const char[] mission, const char[] map);

/**
 * Fired while an AOT map loads (OnMapInit), after AOT removed the entities
 * its map file names and before it places the robot spawn points. The map's
 * entity list is open: a plugin edits it here with SourceMod's EntityLump,
 * or adds robot spawn points with AOT_AddSpawnPoint. Not fired for a map that
 * stays a normal map.
 *
 * A "spawnbot" point added here counts as the map's own: AOT then leaves out
 * the hand-placed "spawnbot" points of the map file and BLU's spawn rooms. A
 * point with another name (for example "spawnbot_giant") is where a mission's
 * robots sent to that name come out; names nobody places get a copy of the
 * "spawnbot" points.
 *
 * @param map       Map that is loading.
 */
forward void AOT_OnMapEdit(const char[] map);

/**
 * Adds a robot spawn point to the map that is loading. Only inside
 * AOT_OnMapEdit (or OnMapInit): SourceMod opens the entity list only then.
 *
 * Use this, not an info_player_teamspawn of your own: AOT turns BLU spawn
 * points it does not know into robot spawns.
 *
 * @param name      Spawn name a mission's "Where" uses, for example "spawnbot".
 * @param origin    Where the robot stands.
 * @param yaw       Which way it looks, in degrees.
 */
stock void AOT_AddSpawnPoint(const char[] name, const float origin[3], float yaw = 0.0)
{
    EntityLumpEntry entry = EntityLump.Get(EntityLump.Append());
    char value[64];
    entry.Append("classname", "info_player_teamspawn");
    entry.Append("targetname", name);
    entry.Append("TeamNum", "3");
    FormatEx(value, sizeof(value), "%f %f %f", origin[0], origin[1], origin[2]);
    entry.Append("origin", value);
    FormatEx(value, sizeof(value), "0 %f 0", yaw);
    entry.Append("angles", value);
    IntToString(AOT_PLACED_SPAWN_ID, value, sizeof(value));
    entry.Append("hammerid", value);
    delete entry;
}

/**
 * Fired while a map loads (OnMapInit), before its entities exist, so another
 * plugin can name the mission it will switch the map to later. AOT then adds
 * that mission's spawn points with the map, which keeps them through round
 * restarts. The map runs the named one in place of a random mission or
 * aot_default_mission. Only the aot_popfile override and a map whose file
 * fixes its first mission (see AOT_GetMapMission) start with their own.
 *
 * @param map       Map that is loading.
 * @param popfile   Set to a mission name to plan it; empty on entry.
 * @param maxlen    Size of popfile.
 * @return          Plugin_Changed when popfile was set, Plugin_Continue otherwise.
 */
forward Action AOT_OnPlanMission(const char[] map, char[] popfile, int maxlen);

/**
 * Fired after AOT loaded a mission on the current map: at map start and on
 * every AOT_LoadMission.
 *
 * @param map       Current map.
 * @param popfile   Mission name.
 */
forward void AOT_OnMissionLoaded(const char[] map, const char[] popfile);

/**
 * Fired about once a second during a wave on an AOT map that has no flag the
 * robots go for (control points, King of the Hill, Payload). AOT then puts an
 * invisible marker on the objective for the robots to walk to, or on a living
 * player the robots fight when the map has no objective it knows. A plugin
 * that leads the robots its own way returns Plugin_Handled and AOT removes its
 * marker.
 *
 * @return          Plugin_Handled to keep AOT's marker off, Plugin_Continue otherwise.
 */
forward Action AOT_OnRobotMarker();

/**
 * One line for automated tests at each moment a test checks (spawn points
 * switched back on, a giant shrunk to fit a door, a stuck robot removed, Tank
 * route, spawn, deploy). Only fired while a plugin listens; the same line is
 * then printed to the server console as "[AOT TRACE] <kind> <detail>".
 *
 * @param kind      Short name, for example "robot_stuck" or "aot_tank_route".
 * @param detail    "key=value" pairs separated by spaces.
 */
forward void AOT_OnTrace(const char[] kind, const char[] detail);

/**
 * Who the humans play (cvar aot_mode). Works on AOT maps and on mvm_ maps.
 */
enum AOT_Mode
{
    AOT_Mode_Defend = 0,   // humans defend on RED, as TF2 made Mann vs. Machine
    AOT_Mode_Mixed = 1,    // each human picks RED or BLU; BLU humans attack with the robots
    AOT_Mode_Team = 2      // all humans play one side, picked at random each map; a vote switches it
};

/**
 * The mode in play. A change to aot_mode waits for the end of the running wave.
 *
 * @return          The mode in play.
 */
native AOT_Mode AOT_GetMode();

/**
 * Asks for a mode. Applied now between waves, otherwise when the running wave
 * ends (AOT_OnModeChanged fires then). It holds until the map changes: each
 * map starts with the mode of the aot_mode cvar, read once the server configs
 * have run, after AOT_OnMissionLoaded. For a mode that lasts, set aot_mode.
 *
 * @param mode      Mode to play.
 */
native void AOT_SetMode(AOT_Mode mode);

/**
 * In team mode, the side all humans play now: 2 (RED) or 3 (BLU), as
 * TFTeam_Red and TFTeam_Blue. 0 in the other modes.
 *
 * @return          The humans' team in team mode, else 0.
 */
native int AOT_GetHumanTeam();

/**
 * A human (not a bot) playing on BLU: with the robots in mixed mode, against
 * them in team mode.
 *
 * @param client    Client index.
 * @return          True for a human on BLU.
 */
native bool AOT_IsBluHuman(int client);

/**
 * A bot that plays in Mann vs. Machine (a robot), on either team: a mission
 * can move robots to RED. TF2 does not tell the mission's robots from bots
 * somebody added (tf_bot_add), so those count too.
 *
 * @param client    Client index.
 * @return          True for a bot on RED or BLU while the map runs Mann vs. Machine.
 */
native bool AOT_IsMissionBot(int client);

/**
 * Fired when the mode in play changes.
 *
 * @param oldMode   Mode played until now.
 * @param newMode   Mode played from now on.
 */
forward void AOT_OnModeChanged(AOT_Mode oldMode, AOT_Mode newMode);

/**
 * What a map is played for, read from the map itself (its entities, at load
 * and again at each round start), not from its name. On an AOT map TF2's game
 * rules say Mann vs. Machine, but only an mvm_ map has a bomb. Also in the
 * read-only cvar aot_objective, as the name in brackets.
 */
enum AOT_Objective
{
    AOT_Objective_None = 0,     // "none": not an AOT or mvm_ map, or not known yet
    AOT_Objective_Bomb = 1,     // "bomb": an mvm_ map; robots carry the bomb to the hatch
    AOT_Objective_Flag = 2,     // "flag": CTF or Special Delivery; robots carry RED's intelligence home
    AOT_Objective_Payload = 3,  // "payload": Payload or Payload Race; there is a cart and no bomb
    AOT_Objective_Points = 4,   // "points": control points (5CP, attack/defend, territorial control)
    AOT_Objective_Hill = 5,     // "hill": King of the Hill
    AOT_Objective_Players = 6   // "players": no objective robots can take (arena, Player Destruction, ...); they hunt RED
};

/**
 * The current map's objective: the round being played once it started, the
 * map's before. The same on an AOT map whichever side the humans play.
 *
 * @param name      Buffer for its name, as in aot_objective ("payload").
 * @param maxlen    Size of name.
 * @return          The objective.
 */
native AOT_Objective AOT_GetObjective(char[] name, int maxlen);

/**
 * Fired when the objective changes: once a map's mode is read (and again
 * with "none" when it ends), and when a round of a map in stages plays
 * another objective.
 *
 * @param objective The objective from now on.
 * @param name      Its name, as in aot_objective.
 */
forward void AOT_OnObjectiveChanged(AOT_Objective objective, const char[] name);

// aot.sp includes this file for its own forwards and defines AOT_PLUGIN first,
// so it does not depend on itself.
#if !defined AOT_PLUGIN
public SharedPlugin __pl_aot =
{
    name = "aot",
    file = "aot.smx",
#if defined REQUIRE_PLUGIN
    required = 1,
#else
    required = 0,
#endif
};

#if !defined REQUIRE_PLUGIN
public void __pl_aot_SetNTVOptional()
{
    MarkNativeAsOptional("AOT_IsActive");
    MarkNativeAsOptional("AOT_IsAotMap");
    MarkNativeAsOptional("AOT_GetMission");
    MarkNativeAsOptional("AOT_LoadMission");
    MarkNativeAsOptional("AOT_RestartWave");
    MarkNativeAsOptional("AOT_GetMapMissionCount");
    MarkNativeAsOptional("AOT_GetMapMission");
    MarkNativeAsOptional("AOT_GetMode");
    MarkNativeAsOptional("AOT_SetMode");
    MarkNativeAsOptional("AOT_GetHumanTeam");
    MarkNativeAsOptional("AOT_IsBluHuman");
    MarkNativeAsOptional("AOT_IsMissionBot");
    MarkNativeAsOptional("AOT_GetCatalogCount");
    MarkNativeAsOptional("AOT_GetCatalogMission");
    MarkNativeAsOptional("AOT_GetCatalogLabel");
    MarkNativeAsOptional("AOT_GetCatalogTier");
    MarkNativeAsOptional("AOT_GetCatalogSource");
    MarkNativeAsOptional("AOT_GetCatalogMap");
    MarkNativeAsOptional("AOT_GetCatalogWaves");
    MarkNativeAsOptional("AOT_GetCatalogRobots");
    MarkNativeAsOptional("AOT_GetCatalogTanks");
    MarkNativeAsOptional("AOT_FindCatalogMission");
    MarkNativeAsOptional("AOT_IsMissionOnMap");
    MarkNativeAsOptional("AOT_GetObjective");
}
#endif
#endif
