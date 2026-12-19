// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of Special Delivery (#71, aot/goal_sd.inc), bots only, on a
// test server (sv_lan 1). Run by tools/goal-sd-lane.sh on an sd_ map:
//   - a stand-in bot joins the humans' side and readies up; it takes no
//     damage, so the wave is never lost for lack of defenders;
//   - while the wave runs it prints the map's Special Delivery state every
//     10 s ([SDTEST] STATE): the Australium (status, carrier, where), the
//     elevator, the capture zone, the robots;
//   - with -aot_sd_test_stops <n> the stand-in stops the first n carriers as
//     a human would: it kills the carrier once the elevator lifts it (or
//     after AOT_SD_TEST_CARRY seconds of carrying), then kills the robots
//     that come near the dropped Australium until it goes home (HOLD), and
//     the test reads the drop, the elevator going down and the return;
//   - it ends (RESULT, then quit) 20 s after a wave was lost, or after
//     -aot_sd_test_seconds (default 900) of wave.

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
// TF_FLAGTYPE_RESOURCE_CONTROL: Special Delivery's Australium.
#define SD_FLAG_TYPE 4
// Seconds of carrying after which a carrier who never reached the lift is stopped.
#define AOT_SD_TEST_CARRY 90
// The elevator counts as lifting once it is this much above where it started.
#define LIFT_RISE 24.0
// After a stop the stand-in holds the dropped Australium this long at most,
// against robots within this many units of it.
#define HOLD_LIMIT 90
#define HOLD_RADIUS 700.0

int g_StandIn;
int g_Ticks;
bool g_Mission;
bool g_Wave;
bool g_Forced;
bool g_Done;
int g_WaveTicks;
int g_LostAt;
int g_Lost;
int g_RoundWins;
char g_LastWin[64];
int g_Pickups;
int g_RobotPickups;
int g_Drops;
int g_Returns;
int g_Captures;
int g_Stops;
int g_HoldKills;
int g_CarryTicks;
int g_StoppedAt;
float g_LiftStart[3];
bool g_LiftKnown;
float g_LiftTop;
bool g_ZonePrinted;

public Plugin myinfo =
{
    name = "AOT Special Delivery test",
    author = "AOT contributors",
    description = "Bots-only in-game test of the robots' objective on sd_ maps",
    version = "1",
    url = ""
};

public void OnPluginStart()
{
    HookEvent("mvm_begin_wave", Event_Wave, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", Event_WaveFailed, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", Event_WaveComplete, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_win", Event_RoundWin);
    HookEvent("teamplay_flag_event", Event_Flag);
}

public void OnMapStart()
{
    g_StandIn = 0;
    g_Ticks = 0;
    g_Mission = false;
    g_Wave = false;
    g_Forced = false;
    g_Done = false;
    g_WaveTicks = 0;
    g_LostAt = 0;
    g_StoppedAt = 0;
    g_LiftKnown = false;
    g_ZonePrinted = false;
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    PrintToServer("[SDTEST] mission loaded map=%s mission=%s human_team=%d", map, popfile, AOT_GetHumanTeam());
    ServerCommand("tf_mvm_min_players_to_start 1");
}

// AOT prints its trace lines itself once a plugin listens.
public void AOT_OnTrace(const char[] kind, const char[] detail)
{
}

public void Event_Wave(Event event, const char[] name, bool dontBroadcast)
{
    g_Wave = true;
    g_LiftKnown = false;
    PrintToServer("[SDTEST] wave began wave=%d", Wave());
}

public void Event_WaveFailed(Event event, const char[] name, bool dontBroadcast)
{
    // TF2 sends it as the mission loads too, before any wave.
    if (!g_Wave)
    {
        return;
    }
    g_Lost++;
    if (g_LostAt == 0)
    {
        g_LostAt = g_Ticks;
    }
    PrintToServer("[SDTEST] WAVE-FAILED wave=%d after %d s of wave captures=%d", Wave(), g_WaveTicks, g_Captures);
}

public void Event_WaveComplete(Event event, const char[] name, bool dontBroadcast)
{
    PrintToServer("[SDTEST] wave complete wave=%d", Wave());
}

public void Event_RoundWin(Event event, const char[] name, bool dontBroadcast)
{
    g_RoundWins++;
    FormatEx(g_LastWin, sizeof(g_LastWin), "team=%d reason=%d", event.GetInt("team"), event.GetInt("winreason"));
    PrintToServer("[SDTEST] round win %s", g_LastWin);
}

public void Event_Flag(Event event, const char[] name, bool dontBroadcast)
{
    int client = event.GetInt("player");
    int type = event.GetInt("eventtype");
    bool robot = IsRobot(client);
    switch (type)
    {
        case 1:
        {
            g_Pickups++;
            if (robot)
            {
                g_RobotPickups++;
            }
        }
        case 2: g_Captures++;
        case 4: g_Drops++;
        case 5: g_Returns++;
    }
    if (type == 5 && g_StoppedAt != 0)
    {
        PrintToServer("[SDTEST] RETURNED home %d s after the stop", g_Ticks - g_StoppedAt);
        g_StoppedAt = 0;
    }
    PrintToServer("[SDTEST] flag event type=%d player=%d team=%d robot=%d lift_z=%.0f", type, client,
        client >= 1 && client <= MaxClients && IsClientInGame(client) ? GetClientTeam(client) : -1, robot, LiftZ());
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
    client = CreateFakeClient("SD Test");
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
            PrintToServer("[SDTEST] no mission yet after %d s", g_Ticks);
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
            PrintToServer("[SDTEST] no wave yet; starting the round");
            GameRules_SetPropFloat("m_flRestartRoundTime", GetGameTime());
        }
        return Plugin_Continue;
    }
    g_WaveTicks++;
    if (standIn > 0 && !IsPlayerAlive(standIn))
    {
        TF2_RespawnPlayer(standIn);
    }
    if (g_LostAt == 0 && standIn > 0 && g_Ticks % 5 == 0 && GameRules_GetProp("m_bInWaitingForPlayers") == 0)
    {
        // Between waves (after a lost wave): ready again for the next try.
        FakeClientCommand(standIn, "tournament_player_readystate 1");
    }
    WatchLift();
    WatchCarrier(standIn);
    if (g_WaveTicks % 10 == 0)
    {
        PrintState();
    }
    int limit = GetCommandLineParamInt("-aot_sd_test_seconds", 900);
    if ((g_LostAt != 0 && g_Ticks - g_LostAt >= 20) || g_WaveTicks >= limit)
    {
        Finish();
        return Plugin_Stop;
    }
    return Plugin_Continue;
}

int Australium()
{
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        if (GetEntProp(flag, Prop_Send, "m_nType") == SD_FLAG_TYPE)
        {
            return flag;
        }
    }
    return -1;
}

int Carrier(int flag)
{
    if (flag == -1 || GetEntProp(flag, Prop_Send, "m_nFlagStatus") != 1)
    {
        return -1;
    }
    int owner = GetEntPropEnt(flag, Prop_Send, "m_hOwnerEntity");
    return owner >= 1 && owner <= MaxClients && IsClientInGame(owner) ? owner : -1;
}

float LiftZ()
{
    int lift = FindEntityByClassname(-1, "func_tracktrain");
    if (lift == -1)
    {
        return 0.0;
    }
    float origin[3];
    GetEntPropVector(lift, Prop_Data, "m_vecAbsOrigin", origin);
    return origin[2];
}

void WatchLift()
{
    int lift = FindEntityByClassname(-1, "func_tracktrain");
    if (lift == -1)
    {
        return;
    }
    float origin[3];
    GetEntPropVector(lift, Prop_Data, "m_vecAbsOrigin", origin);
    if (!g_LiftKnown)
    {
        g_LiftKnown = true;
        g_LiftStart = origin;
        g_LiftTop = origin[2];
        PrintToServer("[SDTEST] lift start %.0f,%.0f,%.0f", origin[0], origin[1], origin[2]);
    }
    if (origin[2] > g_LiftTop + 32.0)
    {
        g_LiftTop = origin[2];
        PrintToServer("[SDTEST] lift up to z=%.0f (start %.0f) carrier=%d", origin[2], g_LiftStart[2], Carrier(Australium()));
    }
    else if (origin[2] < g_LiftTop - 64.0)
    {
        PrintToServer("[SDTEST] lift down to z=%.0f (was %.0f)", origin[2], g_LiftTop);
        g_LiftTop = origin[2];
    }
}

// The stand-in stops the first carriers, as a human defender would, and then
// holds the dropped Australium until it goes home.
void WatchCarrier(int standIn)
{
    int flag = Australium();
    if (g_StoppedAt != 0 && standIn > 0)
    {
        HoldDrop(standIn, flag);
        return;
    }
    int carrier = Carrier(flag);
    if (carrier == -1 || !IsRobot(carrier))
    {
        g_CarryTicks = 0;
        return;
    }
    g_CarryTicks++;
    bool lifting = g_LiftKnown && LiftZ() > g_LiftStart[2] + LIFT_RISE;
    if (g_Stops >= GetCommandLineParamInt("-aot_sd_test_stops", 0) || standIn <= 0 || (!lifting && g_CarryTicks < AOT_SD_TEST_CARRY))
    {
        return;
    }
    g_Stops++;
    g_StoppedAt = g_Ticks;
    float origin[3];
    GetClientAbsOrigin(carrier, origin);
    PrintToServer("[SDTEST] STOP %d: RED's stand-in kills the carrier %d at %.0f,%.0f,%.0f after %d s carrying, lift_z=%.0f lifting=%d",
        g_Stops, carrier, origin[0], origin[1], origin[2], g_CarryTicks, LiftZ(), lifting);
    Kill(carrier, standIn);
}

// After a stop: robots that come near the dropped Australium, or pick it up
// again, die, as under human defenders' fire, until it goes home.
void HoldDrop(int standIn, int flag)
{
    if (flag == -1 || g_Ticks - g_StoppedAt > HOLD_LIMIT)
    {
        PrintToServer("[SDTEST] HOLD over without a return after %d s", g_Ticks - g_StoppedAt);
        g_StoppedAt = 0;
        return;
    }
    float at[3];
    int carrier = Carrier(flag);
    if (carrier != -1)
    {
        GetClientAbsOrigin(carrier, at);
    }
    else
    {
        GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", at);
    }
    float origin[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsRobot(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        GetClientAbsOrigin(client, origin);
        if (client == carrier || GetVectorDistance(origin, at) < HOLD_RADIUS)
        {
            g_HoldKills++;
            PrintToServer("[SDTEST] HOLD kills robot %d near the dropped Australium (carrier=%d, %.0f units) %d s after the stop",
                client, client == carrier, GetVectorDistance(origin, at), g_Ticks - g_StoppedAt);
            Kill(client, standIn);
        }
    }
}

void Kill(int client, int standIn)
{
    SDKHooks_TakeDamage(client, standIn, standIn, float(GetClientHealth(client) * 4 + 5000), DMG_BULLET);
}

void PrintState()
{
    int flag = Australium();
    int carrier = Carrier(flag);
    float at[3];
    if (carrier != -1)
    {
        GetClientAbsOrigin(carrier, at);
    }
    else if (flag != -1)
    {
        GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", at);
    }
    PrintToServer("[SDTEST] STATE t=%d wave=%d flag=%d status=%d off=%d carrier=%d robot=%d at=%.0f,%.0f,%.0f lift_z=%.0f robots=%d pickups=%d/%d drops=%d returns=%d captures=%d stops=%d",
        g_WaveTicks, Wave(), flag, flag != -1 ? GetEntProp(flag, Prop_Send, "m_nFlagStatus") : -1, flag != -1 ? GetEntProp(flag, Prop_Send, "m_bDisabled") : -1,
        carrier, IsRobot(carrier), at[0], at[1], at[2], LiftZ(), CountRobots(), g_RobotPickups, g_Pickups, g_Drops, g_Returns, g_Captures, g_Stops);
    PrintZones();
}

void PrintZones()
{
    int zone = -1;
    float origin[3];
    float mins[3];
    float maxs[3];
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        GetEntPropVector(zone, Prop_Data, "m_vecAbsOrigin", origin);
        GetEntPropVector(zone, Prop_Send, "m_vecMins", mins);
        GetEntPropVector(zone, Prop_Send, "m_vecMaxs", maxs);
        bool open = !GetEntProp(zone, Prop_Data, "m_bDisabled");
        if (!g_ZonePrinted || open)
        {
            PrintToServer("[SDTEST] ZONE %d team=%d open=%d box=%.0f,%.0f,%.0f..%.0f,%.0f,%.0f", zone, GetEntProp(zone, Prop_Send, "m_iTeamNum"), open,
                origin[0] + mins[0], origin[1] + mins[1], origin[2] + mins[2], origin[0] + maxs[0], origin[1] + maxs[1], origin[2] + maxs[2]);
        }
    }
    g_ZonePrinted = true;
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

void Finish()
{
    g_Done = true;
    PrintState();
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[SDTEST] RESULT map=%s wave_seconds=%d lost=%d round_wins=%d last_win=%s robot_pickups=%d drops=%d returns=%d captures=%d stops=%d hold_kills=%d",
        map, g_WaveTicks, g_Lost, g_RoundWins, g_LastWin, g_RobotPickups, g_Drops, g_Returns, g_Captures, g_Stops, g_HoldKills);
    CreateTimer(3.0, Timer_Quit, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
