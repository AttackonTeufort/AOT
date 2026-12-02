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
//            mission: one in configs/aot/popfiles.cfg, the aot_popfile
//            override, or one a plugin names in AOT_OnPlanMission.
//   mission  the name a mission is known by, usually <map>_<template>. Its
//            file is scripts/population/<mission>.pop or, when that file is
//            missing, the shared template scripts/population/<template>.pop
//            (see aot_popfiles.inc).

#include <aot_popfiles>

// Longest mission name AOT keeps.
#define AOT_MAX_MISSION 96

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
 * the map is not an mvm_ map, and configs/aot/popfiles.cfg or the aot_popfile
 * override names a mission for it. Missions that only a plugin names in
 * AOT_OnPlanMission are not counted.
 *
 * @param map       Map name, for example "ctf_2fort".
 * @return          True when the map has an AOT mission.
 */
native bool AOT_IsAotMap(const char[] map);

/**
 * The mission of the current map, by its mission name (not the file name of
 * a shared template).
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
 * Fired while a map loads (OnMapInit), before its entities exist, so another
 * plugin can name the mission it will switch the map to later. AOT then adds
 * that mission's spawn points with the map, which keeps them through round
 * restarts. A map with no mission of its own runs the named one.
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
 * invisible marker on a living RED player for the robots to walk to. A plugin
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
    AOT_Mode_Mixed = 1     // each human picks RED or BLU; BLU humans attack with the robots
};

/**
 * The mode in play. A change to aot_mode waits for the end of the running wave.
 */
native AOT_Mode AOT_GetMode();

/**
 * Asks for a mode. Applied now between waves, otherwise when the running wave
 * ends (AOT_OnModeChanged fires then).
 */
native void AOT_SetMode(AOT_Mode mode);

/**
 * A human (not a bot) playing on BLU, attacking with the robots.
 */
native bool AOT_IsBluHuman(int client);

/**
 * A bot the mission spawned (a robot), on either team: a mission can move
 * robots to RED.
 */
native bool AOT_IsMissionBot(int client);

/**
 * Fired when the mode in play changes.
 */
forward void AOT_OnModeChanged(AOT_Mode oldMode, AOT_Mode newMode);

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
    MarkNativeAsOptional("AOT_GetMode");
    MarkNativeAsOptional("AOT_SetMode");
    MarkNativeAsOptional("AOT_IsBluHuman");
    MarkNativeAsOptional("AOT_IsMissionBot");
}
#endif
#endif
