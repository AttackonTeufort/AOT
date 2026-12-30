// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// In-game check of an Attack on Teufort install. Not part of the release:
// tools/host-check.ts builds it, puts it on a test server next to the release
// and reads its lines from the server console.
//
// It uses stock SourceMod and AOT's public API (include/aot.inc) only, the
// way any plugin built on AOT does. On each map of the list it puts one
// stand-in player on the humans' side (RED, or BLU on a reversed map), readies it, waits for wave 1, watches the robots
// for 45 seconds and prints one line:
//   [HOSTCHECK] RESULT map=<map> active=<0|1> mission=<name> wave=<0|1>
//               robots=<spawned> moved=<left spawn> farthest=<units> mode=<n>
//               won=<0|1: the robots took an objective in the watch>
// It also uses what AOT gives people who add maps and missions, and prints:
//   [HOSTCHECK] EXTEND map=<map> missions=<listed in the map's file>
//               first=<0|1: the first listed mission is the one that ran, or
//                      aot_default_mission on a map that lists none>
//               edit=<0|1: the spawn point added in AOT_OnMapEdit is on the map>
//               saved=<0|1: sm_aot_spawn wrote its line to the map's file>
//               refused=<0|1: sm_aot_spawn wrote nothing for coordinates
//                        that are not numbers>
//               intact=<0|1: after the write the file still lists its
//                       missions, and no temporary file is left>
// After the watch it reports the nests AOT made for the robot Engineers and
// what they built ([HOSTCHECK] NESTS, aot_host_check/nests.inc; a watch that
// saw a robot Engineer but no robot sentry yet goes on for up to
// NEST_EXTRA_SECONDS more), plays wave 1 to its end and readies for wave 2
// ([HOSTCHECK] PLAY, aot_host_check/play.inc), then prints the robot icons
// of every wave of the mission
// ([HOSTCHECK] ICONS, aot_host_check/wave_icons.inc). After the watch it also
// checks the money AOT writes on a BLU human's screen ([HOSTCHECK] CASHHUD,
// aot_host_check/cash_hud.inc). It reports the cash left on the ground at the
// win and checks that a mission change takes the upgrades back
// ([HOSTCHECK] WAVECASH and UPGRADES, aot_host_check/money.inc), and that no
// intel nobody carries was on the players' HUD ([HOSTCHECK] INTEL,
// aot_host_check/intel.inc). It also sends a Tank ([HOSTCHECK] TANK,
// aot_host_check/tank.inc), and says of each wave on a map with a cart what it
// was played on ([HOSTCHECK] PART, aot_host_check/parts.inc).
// A map with no navigation mesh is first given one by AOT (its nav.inc); the
// map loads again after that and the check starts over, after printing
//   [HOSTCHECK] NAV map=<map> seconds=<how long the mesh took>
//               switch=<1 switched to the second listed mission, 0 it failed,
//                       -1 the map lists one mission> popfile=<what TF2 runs>
// and asks AOT whether a player could join, during and after the build
// ([HOSTCHECK] NAVJOIN, aot_host_check/nav_join.inc).
// With data/aot_host_check_sweep.txt it then loads every mission of the
// catalogue the map offers ([HOSTCHECK] SWEEP, aot_host_check/sweep.inc),
// then changes to the next map, and prints "[HOSTCHECK] DONE" after the last.
// The list is addons/sourcemod/data/aot_host_check_maps.txt, one map a line.
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <tf2>
#include <tf2_stocks>
#include <profiler>
#include <dhooks>
#include <aot>
int g_StandIn;
bool g_Mission;
bool g_Wave;
#include "aot_host_check/map_state.inc"
#include "aot_host_check/wave_icons.inc"
#include "aot_host_check/sweep.inc"
#include "aot_host_check/robots.inc"
#include "aot_host_check/nests.inc"
#include "aot_host_check/points.inc"
#include "aot_host_check/attack.inc"
#include "aot_host_check/play.inc"
#include "aot_host_check/closet.inc"
#include "aot_host_check/payload.inc"
#include "aot_host_check/cash_hud.inc"
#include "aot_host_check/money.inc"
#include "aot_host_check/intel.inc"
#include "aot_host_check/tank.inc"
#include "aot_host_check/side.inc"
#include "aot_host_check/parts.inc"
#include "aot_host_check/sounds.inc"
#include "aot_host_check/nav_join.inc"

#define MAPS_FILE "data/aot_host_check_maps.txt"
// Seconds a map gets to load its mission before it is reported as not AOT.
#define MISSION_WAIT 90
// Seconds after the mission before the stand-in joins, so the map has settled.
#define JOIN_AFTER 10
// Seconds after the mission before the round is started by hand, and before
// the map is reported as having no wave.
#define FORCE_AFTER 70
#define GIVE_UP_AFTER 130
// Seconds of wave 1 the robots are watched, and how far counts as "left spawn".
#define WATCH_SECONDS 45
#define MOVED_UNITS 500.0
#define NEST_EXTRA_SECONDS 45
// The spawn point this plugin adds while a map loads, and the one it saves
// to the map's file with sm_aot_spawn. No mission sends robots to them.
#define EDIT_SPAWN "aot_host_check_edit"
#define SAVED_SPAWN "aot_host_check_saved"
// The spawn name it gives sm_aot_spawn with coordinates that are not numbers.
#define REFUSED_SPAWN "aot_host_check_refused"
// A map file of tricky lines tools/host-check.ts installs (tools/map-file-cases.ts).
#define CASES_MAP "aot_host_check_cases"

int g_Ticks;
int g_MissionTicks;
int g_WaveTicks;
bool g_Done;
bool g_Forced;
bool g_Listed;
bool g_CasesChecked;
// AOT_OnMapEdit was fired for this map; reset by the next map's load.
bool g_Edited;
int g_Loads;
int g_Switch;
bool g_First;
// Missions the map's file listed when the mission loaded, before sm_aot_spawn.
int g_StartMissions;

public Plugin myinfo =
{
    name = "AOT host check",
    author = "AOT contributors",
    description = "In-game check of an Attack on Teufort install",
    version = "1",
    url = ""
};

public void OnPluginStart()
{
    HookEvent("mvm_begin_wave", Event_Wave);
    HookEvent("player_spawn", Event_Spawn);
    InitNavWork();
}

public void OnMapStart()
{
    g_StandIn = 0;
    SoundsMapStart();
    g_Ticks = 0;
    g_MissionTicks = 0;
    g_WaveTicks = 0;
    g_Mission = false;
    g_Wave = false;
    g_Done = false;
    g_Forced = false;
    g_Loads = 0;
    g_Switch = -1;
    g_First = false;
    g_StartMissions = 0;
    NavSawMapStart();
    ResetRobots();
    ResetTank();
    ResetPlay();
    ResetClosets();
    ResetPayload();
    ResetCashHud();
    ResetNests();
    ResetMoney();
    ResetSide();
    ResetIntel();
    if (!g_Listed)
    {
        g_Listed = true;
        PrintLoadedPlugins();
    }
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

// What else runs on the server: a standalone check expects AOT and this
// plugin only.
void PrintLoadedPlugins()
{
    char names[512];
    char name[PLATFORM_MAX_PATH];
    int count = 0;
    Handle plugins = GetPluginIterator();
    while (MorePlugins(plugins))
    {
        GetPluginFilename(ReadPlugin(plugins), name, sizeof(name));
        Format(names, sizeof(names), "%s%s%s", names, count > 0 ? " " : "", name);
        count++;
    }
    delete plugins;
    char version[64];
    ConVar sourcemod = FindConVar("sourcemod_version");
    if (sourcemod != null)
    {
        sourcemod.GetString(version, sizeof(version));
    }
    PrintToServer("[HOSTCHECK] sourcemod=%s plugins=%d %s", version, count, names);
}

// Not in OnMapInit: AOT's own OnMapInit, which fires AOT_OnMapEdit, can run
// before this plugin's.
public void OnMapEnd()
{
    g_Edited = false;
}

// While an AOT map loads: one spawn point of this plugin's own.
public void AOT_OnMapEdit(const char[] map)
{
    g_Edited = true;
    float origin[3];
    AOT_AddSpawnPoint(EDIT_SPAWN, origin, 90.0);
}

// AOT starts making a mesh on a map that has none (its nav.inc), or the
// robots took an objective (robots.inc).
public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    PayloadSawTrace(kind, detail);
    AttackSawTrace(kind, detail);
    RequiredSawTrace(kind);
    SawTankTrace(kind, detail);
    CashHudSawTrace(kind, detail, GetClientOfUserId(g_StandIn));
    if (StrEqual(kind, "aot_objective") && g_Wave && !g_Done)
    {
        SawObjectiveTrace(detail);
    }
    NavSawTrace(kind, detail);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    g_Loads++;
    if (g_Loads == 1)
    {
        g_StartMissions = AOT_GetMapMissionCount(map);
    }
    PrintToServer("[HOSTCHECK] mission loaded map=%s mission=%s active=%d", map, popfile, AOT_IsActive());
    SweepSawMission(popfile);
    IntelSawMission();
    // One player may start a wave, as the README tells a small server to set.
    ServerCommand("tf_mvm_min_players_to_start 1");
    if (g_Loads == 1)
    {
        // The admin commands, as the server console gives them.
        ServerCommand("sm_aot_maps");
        ServerCommand("sm_aot_check");
        ServerCommand("sm_aot_missions");
        ServerCommand("sm_aot_spawn %s 1 2 3 90", SAVED_SPAWN);
        ServerCommand("sm_aot_spawn %s a b c", REFUSED_SPAWN);
        if (!g_CasesChecked)
        {
            // tools/host-check.ts compares the answer with tools/map-files.ts.
            g_CasesChecked = true;
            ServerCommand("sm_aot_check %s", CASES_MAP);
        }
    }
}

int StandIn()
{
    int client = GetClientOfUserId(g_StandIn);
    if (client > 0 && IsClientInGame(client))
    {
        if (GetClientTeam(client) != HumanSide())
        {
            JoinSide(client);
        }
        return client;
    }
    // TF2 would kick an idle stand-in.
    ServerCommand("mp_idledealmethod 0");
    client = CreateFakeClient("Host Check");
    if (client <= 0)
    {
        return 0;
    }
    g_StandIn = GetClientUserId(client);
    if (HumanSide() == view_as<int>(TFTeam_Blue))
    {
        // On a reversed map AOT counts BLU's humans for the ready-up: the
        // stand-in has to be one (aot_test_human), before it joins.
        ServerCommand("aot_test_human #%d 1", g_StandIn);
        ServerExecute();
    }
    JoinSide(client);
    FillRobotPool(client);
    SDKHook(client, SDKHook_OnTakeDamage, OnStandInDamage);
    return client;
}

// Mission robots alive on RED now (a reversed map's robots play RED).
int CountRedRobots()
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client) && GetClientTeam(client) == view_as<int>(TFTeam_Red))
        {
            count++;
        }
    }
    return count;
}

// The humans' side: BLU on a map AOT loaded reversed, else RED.
int HumanSide()
{
    return AOT_GetHumanTeam() == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
}

void JoinSide(int client)
{
    ChangeClientTeam(client, HumanSide());
    TF2_SetPlayerClass(client, TFClass_Soldier, false, true);
    TF2_RespawnPlayer(client);
}

// The stand-in stays alive, so the wave is never lost for lack of defenders.
public Action OnStandInDamage(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    damage = 0.0;
    return Plugin_Handled;
}

public void Event_Wave(Event event, const char[] name, bool dontBroadcast)
{
    PartsSawWaveBegin();
    SoundsSawWaveBegin();
    if (!g_Wave)
    {
        g_Wave = true;
        PrintToServer("[HOSTCHECK] wave 1 began %d s after the mission loaded", g_MissionTicks);
        PlayWaveBegan();
        return;
    }
    PlaySawWaveBegin();
}

public void Event_Spawn(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (client <= 0 || !g_Wave || !IsFakeClient(client) || !AOT_IsMissionBot(client))
    {
        return;
    }
    SawRobotSpawn(client);
    PayloadSawSpawn(client);
}

public Action Timer_Tick(Handle timer)
{
    if (g_Done)
    {
        return Plugin_Stop;
    }
    if (g_NavMaking)
    {
        return Plugin_Continue;
    }
    g_Ticks++;
    if (!g_Mission)
    {
        // Not an AOT map, or AOT did not load.
        return g_Ticks >= MISSION_WAIT ? Finish() : Plugin_Continue;
    }
    g_MissionTicks++;
    int standIn = g_MissionTicks >= JOIN_AFTER ? StandIn() : 0;
    PlayTick(standIn);
    if (!g_Wave)
    {
        WaitForWave(standIn);
        return g_MissionTicks >= GIVE_UP_AFTER ? Finish() : Plugin_Continue;
    }
    g_WaveTicks++;
    MeasureRobots();
    WatchNests();
    bool building = g_NestEngineers > 0 && g_NestSentries == 0 && g_WaveTicks < WATCH_SECONDS + NEST_EXTRA_SECONDS;
    return g_WaveTicks >= WATCH_SECONDS && !building && !RobotsStayClose(g_WaveTicks - WATCH_SECONDS) ? Finish() : Plugin_Continue;
}

void WaitForWave(int standIn)
{
    if (!LockedTries(standIn) && standIn > 0 && g_MissionTicks % 5 == 0)
    {
        if (!IsPlayerAlive(standIn))
        {
            TF2_RespawnPlayer(standIn);
        }
        FakeClientCommand(standIn, "tournament_player_readystate 1");
    }
    // TF2 sometimes takes the ready and starts no countdown; a host would
    // press F4 again. Start the round the way the countdown would.
    if (g_MissionTicks >= FORCE_AFTER && !g_Forced)
    {
        g_Forced = true;
        PrintToServer("[HOSTCHECK] no wave %d s after ready-up; starting the round", FORCE_AFTER - JOIN_AFTER);
        GameRules_SetPropFloat("m_flRestartRoundTime", GetGameTime());
    }
}

Action Finish()
{
    g_Done = true;
    float farthest;
    int moved = CountMovedRobots(MOVED_UNITS, farthest);
    char map[PLATFORM_MAX_PATH];
    char mission[AOT_MAX_MISSION];
    GetCurrentMap(map, sizeof(map));
    AOT_GetMission(mission, sizeof(mission));
    PrintToServer("[HOSTCHECK] RESULT map=%s active=%d mission=%s wave=%d robots=%d moved=%d farthest=%.0f mode=%d won=%d",
        map, AOT_IsActive(), mission, g_Wave, g_Spawned, moved, farthest, view_as<int>(AOT_GetMode()), g_RobotsWon);
    PrintToServer("[HOSTCHECK] SIDE map=%s humans=%d robots_red=%d", map, HumanSide(), CountRedRobots());
    PrintCashHud(map, GetClientOfUserId(g_StandIn), HumanSide());
    PrintFlags(GetClientOfUserId(g_StandIn));
    PrintNests(map);
    PrintNavWork(map);
    g_First = RanExpectedMission(map, mission, g_StartMissions);
    StartPlay(g_Wave);
    return Plugin_Stop;
}

// After the icons of the last wave. A map that lists a second mission
// switches to it now; the next map waits a few seconds, in which TF2 loads it.
void LeaveMap()
{
    // A switch of side at wave 2 (side.inc), the Tank, a boss, then the upgrade check
    // (money.inc); each comes back here when done.
    if (StartSideSwitch() || StartTank() || StartBoss() || StartUpgrades())
    {
        return;
    }
    char map[PLATFORM_MAX_PATH];
    char listed[AOT_MAX_MISSION];
    GetCurrentMap(map, sizeof(map));
    if (AOT_GetMapMission(map, 1, listed, sizeof(listed)))
    {
        int loads = g_Loads;
        g_Switch = (AOT_LoadMission(listed) && g_Loads == loads + 1) ? 1 : 0;
    }
    int standIn = GetClientOfUserId(g_StandIn);
    if (standIn > 0 && IsClientInGame(standIn))
    {
        KickClient(standIn);
    }
    CreateTimer(6.0, Timer_NextMap, _, TIMER_FLAG_NO_MAPCHANGE);
}

// The map's last line, the sweep if there is one, then the next map.
public Action Timer_NextMap(Handle timer)
{
    char current[PLATFORM_MAX_PATH];
    GetCurrentMap(current, sizeof(current));
    char mission[AOT_MAX_MISSION];
    char listed[AOT_MAX_MISSION];
    char popfile[PLATFORM_MAX_PATH];
    AOT_GetMission(mission, sizeof(mission));
    GetRunningPopfile(popfile, sizeof(popfile));
    if (g_Switch == 1 && !(AOT_GetMapMission(current, 1, listed, sizeof(listed)) && StrEqual(listed, mission, false)))
    {
        g_Switch = 0;
    }
    PrintToServer("[HOSTCHECK] EXTEND map=%s missions=%d first=%d edit=%d saved=%d refused=%d intact=%d switch=%d popfile=%s",
        current, AOT_GetMapMissionCount(current), g_First, g_Edited && CountSpawnPoints(EDIT_SPAWN) > 0,
        HasSpawnLine(current, SAVED_SPAWN, "1.00 2.00 3.00 90"), !HasSpawnLine(current, REFUSED_SPAWN, ""),
        IsMapFileIntact(current, g_StartMissions), g_Switch, popfile);
    PrintIntel(current);
    if (!StartSweep(current))
    {
        ChangeToNextMap(current);
    }
    return Plugin_Stop;
}

// The map after the current one in the list; the first one when the current
// map is not listed. After the last, the check is done.
void ChangeToNextMap(const char[] current)
{
    char path[PLATFORM_MAX_PATH];
    char line[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), MAPS_FILE);
    ArrayList list = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
    File maps = OpenFile(path, "r");
    while (maps != null && maps.ReadLine(line, sizeof(line)))
    {
        TrimString(line);
        if (line[0] != '\0')
        {
            list.PushString(line);
        }
    }
    delete maps;
    int next = list.FindString(current) + 1;
    if (next >= list.Length)
    {
        delete list;
        PrintToServer("[HOSTCHECK] DONE");
        return;
    }
    list.GetString(next, line, sizeof(line));
    delete list;
    PrintToServer("[HOSTCHECK] changing to %s", line);
    ForceChangeLevel(line, "AOT host check");
}
