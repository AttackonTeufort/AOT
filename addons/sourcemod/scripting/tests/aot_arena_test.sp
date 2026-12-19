// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of Arena (#71, aot/goal_arena.inc), bots only, on a test server
// (sv_lan 1). Run by tools/goal-lane-win.sh (GOAL_MODE=arena) on arena_ maps:
//   - a stand-in bot joins the humans' side and readies up; it takes no damage,
//     so the wave is never lost for lack of defenders;
//   - every 10 s of wave it prints the Arena point ([ARENATEST] STATE);
//   - with -aot_arena_test_blocks <n> (default 2) the stand-in blocks the point
//     n times as a human would, each for -aot_arena_test_hold seconds (default
//     25): first as it unlocks, then once the robots' capture is under way. It
//     goes back to its spawn room after each block, so the robots can capture;
//   - it ends (RESULT, then quit) 20 s after a wave was lost, or after
//     -aot_arena_test_seconds (default 900) of wave.

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <tf2>
#include <tf2_stocks>
#include <aot>

#define JOIN_AFTER 10
#define FORCE_AFTER 70
// MAX_CONTROL_POINTS: the objective resource's arrays are by point and team.
#define MAX_POINTS 8
// The first block starts this many seconds before the point unlocks.
#define BLOCK_LEAD 3.0
// The stand-in is put back in the point when pushed this far from its middle.
#define BLOCK_DRIFT 64.0

int g_StandIn;
int g_Ticks;
bool g_Mission;
bool g_Wave;
bool g_Forced;
bool g_Done;
int g_WaveTicks;
int g_LostAt;
int g_Lost;
int g_LostToPoint;
bool g_RobotCapThisWave;
int g_RoundWins;
char g_LastWin[64];
int g_UnlockAfter = -1;
int g_RobotCaps;
int g_HumanCaps;
int g_BlockEvents;
// Blocks: how many began, whether one runs, and what it saw.
int g_Blocks;
int g_BlocksOk;
bool g_Holding;
int g_HoldStart;
float g_HoldPerc;
int g_HoldContested;
int g_HoldBlocked;
int g_HoldRobotCaps;
int g_Contested;
float g_Still[3];

public Plugin myinfo =
{
    name = "AOT Arena test",
    author = "AOT contributors",
    description = "Bots-only in-game test of the robots' objective on arena_ maps",
    version = "1",
    url = ""
};

public void OnPluginStart()
{
    HookEvent("mvm_begin_wave", Event_Wave, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", Event_WaveFailed, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_win", Event_RoundWin);
    HookEvent("teamplay_point_unlocked", Event_Unlocked);
    HookEvent("teamplay_point_captured", Event_Captured);
    HookEvent("teamplay_capture_blocked", Event_Blocked);
}

// Each run of the lane is one map on a fresh server.
public void OnMapStart()
{
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
    CreateTimer(0.2, Timer_Watch, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    PrintToServer("[ARENATEST] mission loaded map=%s mission=%s human_team=%d", map, popfile, AOT_GetHumanTeam());
    ServerCommand("tf_mvm_min_players_to_start 1");
}

// AOT prints its trace lines itself once a plugin listens.
public void AOT_OnTrace(const char[] kind, const char[] detail)
{
}

public void Event_Wave(Event event, const char[] name, bool dontBroadcast)
{
    g_Wave = true;
    g_RobotCapThisWave = false;
    PrintToServer("[ARENATEST] wave began wave=%d", Wave());
}

public void Event_WaveFailed(Event event, const char[] name, bool dontBroadcast)
{
    // TF2 sends it as the mission loads too, before any wave.
    if (!g_Wave)
    {
        return;
    }
    g_Lost++;
    if (g_RobotCapThisWave)
    {
        g_LostToPoint++;
    }
    if (g_LostAt == 0)
    {
        g_LostAt = g_Ticks;
    }
    PrintToServer("[ARENATEST] WAVE-FAILED wave=%d after %d s of wave robot_capture=%d", Wave(), g_WaveTicks, g_RobotCapThisWave);
}

public void Event_RoundWin(Event event, const char[] name, bool dontBroadcast)
{
    g_RoundWins++;
    FormatEx(g_LastWin, sizeof(g_LastWin), "team=%d reason=%d", event.GetInt("team"), event.GetInt("winreason"));
    PrintToServer("[ARENATEST] round win %s", g_LastWin);
}

public void Event_Unlocked(Event event, const char[] name, bool dontBroadcast)
{
    if (g_Wave && g_UnlockAfter == -1)
    {
        g_UnlockAfter = g_WaveTicks;
    }
    PrintToServer("[ARENATEST] point unlocked cp=%d after %d s of wave", event.GetInt("cp"), g_WaveTicks);
}

public void Event_Captured(Event event, const char[] name, bool dontBroadcast)
{
    int team = event.GetInt("team");
    char cappers[MAXPLAYERS + 1];
    event.GetString("cappers", cappers, sizeof(cappers));
    bool robots = team != HumanSide();
    if (robots && g_Wave)
    {
        g_RobotCaps++;
        g_RobotCapThisWave = true;
        if (g_Holding)
        {
            g_HoldRobotCaps++;
        }
    }
    else if (!robots)
    {
        g_HumanCaps++;
    }
    PrintToServer("[ARENATEST] CAPTURED cp=%d team=%d robots=%d cappers=%d first_robot=%d holding=%d after %d s of wave",
        event.GetInt("cp"), team, robots, strlen(cappers), IsRobot(cappers[0]), g_Holding, g_WaveTicks);
}

public void Event_Blocked(Event event, const char[] name, bool dontBroadcast)
{
    g_BlockEvents++;
    PrintToServer("[ARENATEST] capture blocked cp=%d blocker=%d victim=%d", event.GetInt("cp"), event.GetInt("blocker"), event.GetInt("victim"));
}

bool IsRobot(int client)
{
    return client >= 1 && client <= MaxClients && IsClientInGame(client) && AOT_IsMissionBot(client) && GetClientTeam(client) != HumanSide();
}

int Wave()
{
    int objective = FindEntityByClassname(-1, "tf_objective_resource");
    return objective != -1 ? GetEntProp(objective, Prop_Send, "m_nMannVsMachineWaveCount") : 0;
}

int HumanSide()
{
    return AOT_GetHumanTeam() == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
}

int RobotSide()
{
    return HumanSide() == view_as<int>(TFTeam_Red) ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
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
    ServerCommand("mp_idledealmethod 0");
    client = CreateFakeClient("Arena Test");
    if (client <= 0)
    {
        return 0;
    }
    g_StandIn = GetClientUserId(client);
    if (HumanSide() == view_as<int>(TFTeam_Blue))
    {
        ServerCommand("aot_test_human #%d 1", g_StandIn);
        ServerExecute();
    }
    JoinSide(client);
    SDKHook(client, SDKHook_OnTakeDamage, OnStandInDamage);
    return client;
}

void JoinSide(int client)
{
    ChangeClientTeam(client, HumanSide());
    TF2_SetPlayerClass(client, TFClass_Soldier, false, true);
    TF2_RespawnPlayer(client);
}

public Action OnStandInDamage(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    damage = 0.0;
    return Plugin_Handled;
}

// ---- The point ---------------------------------------------------------------------

int PointIndex()
{
    int best = -1;
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
        if (index >= 0 && index < MAX_POINTS && (best == -1 || index < best))
        {
            best = index;
        }
    }
    return best;
}

int Res(const char[] prop, int element)
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    return resource != -1 ? GetEntProp(resource, Prop_Send, prop, _, element) : -1;
}

float ResFloat(const char[] prop, int element)
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    return resource != -1 ? GetEntPropFloat(resource, Prop_Send, prop, element) : -1.0;
}

float UnlockIn(int index)
{
    float at = ResFloat("m_flUnlockTimes", index);
    return at > 0.0 ? at - GetGameTime() : 0.0;
}

// The middle of the point's capture area (a player put there drops to its
// floor). False without one.
bool PointMiddle(float middle[3])
{
    int area = FindEntityByClassname(-1, "trigger_capture_area");
    if (area == -1)
    {
        return false;
    }
    float mins[3];
    float maxs[3];
    GetEntPropVector(area, Prop_Data, "m_vecAbsOrigin", middle);
    GetEntPropVector(area, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(area, Prop_Send, "m_vecMaxs", maxs);
    for (int axis = 0; axis < 3; axis++)
    {
        middle[axis] += (mins[axis] + maxs[axis]) * 0.5;
    }
    return true;
}

// ---- Blocks ------------------------------------------------------------------------

// Five times a second: is it time to step into the point?
public Action Timer_Watch(Handle timer)
{
    if (g_Done)
    {
        return Plugin_Stop;
    }
    int index = PointIndex();
    int standIn = GetClientOfUserId(g_StandIn);
    if (!g_Wave || g_Holding || g_LostAt != 0 || index == -1 || standIn <= 0 || !IsClientInGame(standIn)
        || g_Blocks >= GetCommandLineParamInt("-aot_arena_test_blocks", 2))
    {
        return Plugin_Continue;
    }
    bool locked = Res("m_bCPLocked", index) != 0;
    float left = UnlockIn(index);
    bool capping = !locked && Res("m_iCappingTeam", index) == RobotSide() && ResFloat("m_flLazyCapPerc", index) > 0.0;
    // The first block as the point unlocks, or (a point that never locked) as
    // soon as the robots capture.
    if (capping || (g_Blocks == 0 && locked && left > 0.0 && left <= BLOCK_LEAD))
    {
        StartBlock(standIn, index);
    }
    return Plugin_Continue;
}

void StartBlock(int standIn, int index)
{
    float middle[3];
    if (!PointMiddle(middle))
    {
        return;
    }
    if (!IsPlayerAlive(standIn))
    {
        TF2_RespawnPlayer(standIn);
    }
    g_Blocks++;
    g_Holding = true;
    g_HoldStart = g_Ticks;
    g_HoldPerc = ResFloat("m_flLazyCapPerc", index);
    g_HoldContested = 0;
    g_HoldBlocked = 0;
    g_HoldRobotCaps = 0;
    TeleportEntity(standIn, middle, NULL_VECTOR, g_Still);
    PrintToServer("[ARENATEST] BLOCK %d starts: the stand-in stands in the point at %.0f,%.0f,%.0f locked=%d unlock_in=%.0f capping=%d perc=%.2f robots_on=%d",
        g_Blocks, middle[0], middle[1], middle[2], Res("m_bCPLocked", index), UnlockIn(index), Res("m_iCappingTeam", index), g_HoldPerc,
        Res("m_iNumTeamMembers", index + RobotSide() * MAX_POINTS));
}

// Every second of a block: keep the stand-in in the point, and see what it does.
void Hold(int standIn, int index)
{
    float middle[3];
    float at[3];
    if (standIn > 0 && PointMiddle(middle))
    {
        if (!IsPlayerAlive(standIn))
        {
            TF2_RespawnPlayer(standIn);
        }
        GetClientAbsOrigin(standIn, at);
        at[2] = middle[2];
        if (GetVectorDistance(at, middle) > BLOCK_DRIFT)
        {
            TeleportEntity(standIn, middle, NULL_VECTOR, g_Still);
        }
    }
    int robotsOn = Res("m_iNumTeamMembers", index + RobotSide() * MAX_POINTS);
    int humansOn = Res("m_iNumTeamMembers", index + HumanSide() * MAX_POINTS);
    bool blocked = Res("m_bBlocked", index) != 0;
    if (robotsOn > 0 && humansOn > 0 && Res("m_bCPLocked", index) == 0)
    {
        g_HoldContested++;
        g_Contested++;
    }
    if (blocked)
    {
        g_HoldBlocked++;
    }
    int held = g_Ticks - g_HoldStart;
    if (held % 5 == 0)
    {
        PrintToServer("[ARENATEST] BLOCK %d t=%d locked=%d owner=%d capping=%d blocked=%d perc=%.2f robots_on=%d humans_on=%d",
            g_Blocks, held, Res("m_bCPLocked", index), Res("m_iOwner", index), Res("m_iCappingTeam", index), blocked,
            ResFloat("m_flLazyCapPerc", index), robotsOn, humansOn);
    }
    if (held < GetCommandLineParamInt("-aot_arena_test_hold", 25) && g_LostAt == 0)
    {
        return;
    }
    // Held: the robots stood in the point with the stand-in, and did not take it.
    bool ok = g_HoldContested > 0 && g_HoldRobotCaps == 0;
    if (ok)
    {
        g_BlocksOk++;
    }
    PrintToServer("[ARENATEST] BLOCK %d over after %d s: contested_s=%d blocked_s=%d robot_caps=%d perc %.2f -> %.2f owner=%d ok=%d",
        g_Blocks, held, g_HoldContested, g_HoldBlocked, g_HoldRobotCaps, g_HoldPerc, ResFloat("m_flLazyCapPerc", index), Res("m_iOwner", index), ok);
    g_Holding = false;
    if (standIn > 0)
    {
        TF2_RespawnPlayer(standIn);
    }
}

// ---- The tick ----------------------------------------------------------------------

public Action Timer_Tick(Handle timer)
{
    if (g_Done)
    {
        return Plugin_Stop;
    }
    g_Ticks++;
    if (!g_Mission)
    {
        if (g_Ticks % 30 == 0)
        {
            PrintToServer("[ARENATEST] no mission yet after %d s", g_Ticks);
        }
        return Plugin_Continue;
    }
    int standIn = g_Ticks >= JOIN_AFTER ? StandIn() : 0;
    if (!g_Wave)
    {
        if (standIn > 0 && g_Ticks % 5 == 0)
        {
            if (!IsPlayerAlive(standIn))
            {
                TF2_RespawnPlayer(standIn);
            }
            FakeClientCommand(standIn, "tournament_player_readystate 1");
        }
        if (g_Ticks >= FORCE_AFTER && !g_Forced)
        {
            g_Forced = true;
            PrintToServer("[ARENATEST] no wave yet; starting the round");
            GameRules_SetPropFloat("m_flRestartRoundTime", GetGameTime());
        }
        return Plugin_Continue;
    }
    g_WaveTicks++;
    if (standIn > 0 && !IsPlayerAlive(standIn))
    {
        TF2_RespawnPlayer(standIn);
    }
    int index = PointIndex();
    if (g_Holding && index != -1)
    {
        Hold(standIn, index);
    }
    if (g_WaveTicks % 10 == 0)
    {
        PrintState(index);
    }
    int limit = GetCommandLineParamInt("-aot_arena_test_seconds", 900);
    if ((g_LostAt != 0 && g_Ticks - g_LostAt >= 20) || g_WaveTicks >= limit)
    {
        Finish(index);
        return Plugin_Stop;
    }
    return Plugin_Continue;
}

void PrintState(int index)
{
    if (index == -1)
    {
        PrintToServer("[ARENATEST] STATE t=%d wave=%d no control point", g_WaveTicks, Wave());
        return;
    }
    PrintToServer("[ARENATEST] STATE t=%d wave=%d locked=%d unlock_in=%.0f owner=%d capping=%d blocked=%d perc=%.2f robots_on=%d humans_on=%d robots=%d robot_caps=%d human_caps=%d",
        g_WaveTicks, Wave(), Res("m_bCPLocked", index), UnlockIn(index), Res("m_iOwner", index), Res("m_iCappingTeam", index),
        Res("m_bBlocked", index), ResFloat("m_flLazyCapPerc", index), Res("m_iNumTeamMembers", index + RobotSide() * MAX_POINTS),
        Res("m_iNumTeamMembers", index + HumanSide() * MAX_POINTS), CountRobots(), g_RobotCaps, g_HumanCaps);
}

int CountRobots()
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsRobot(client) && IsPlayerAlive(client))
        {
            count++;
        }
    }
    return count;
}

void Finish(int index)
{
    g_Done = true;
    PrintState(index);
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[ARENATEST] RESULT map=%s wave_seconds=%d unlock_after=%d lost=%d lost_to_point=%d robot_caps=%d human_caps=%d blocks=%d blocks_ok=%d contested_s=%d block_events=%d round_wins=%d last_win=%s",
        map, g_WaveTicks, g_UnlockAfter, g_Lost, g_LostToPoint, g_RobotCaps, g_HumanCaps, g_Blocks, g_BlocksOk, g_Contested, g_BlockEvents,
        g_RoundWins, g_LastWin);
    CreateTimer(3.0, Timer_Quit, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
