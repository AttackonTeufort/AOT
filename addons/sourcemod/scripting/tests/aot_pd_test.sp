// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of Player Destruction (#71, aot/goal_pd.inc), bots only, on a
// test server (sv_lan 1). Run by tools/goal-pd-lane.sh on a pd_ map:
//   - a stand-in bot joins the humans' side and readies up; it takes no
//     damage, so the wave is never lost for lack of defenders;
//   - with no human to kill them, it kills a robot that has been out of its
//     spawn for a while every -aot_pd_test_kill seconds (default 7), so the
//     robots' deaths drop pickups along their way;
//   - while the wave runs it prints the map's Player Destruction state every
//     10 s ([PDTEST] STATE): both scores, the win score, the pickups (type,
//     status, carrier, points, nearest robot), the capture zones and the
//     robots carrying points;
//   - it ends (RESULT, then quit) 20 s after a wave was lost, or after
//     -aot_pd_test_seconds (default 900) of wave.
// -aot_pd_test_max <n> lowers the map's win score to n, so a short run can
// see the wave lost to it. RESULT ok=1: a running wave was lost and AOT said
// it was lost to the banked points (aot_objective objective=pd
// result=red_loses); the mvm_wave_failed TF2 sends as the mission loads is
// not a loss.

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
// Seconds a robot is alive before the test may kill it: out of its spawn.
#define KILL_ALIVE 12.0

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
int g_MaxSet;
int g_Kills;
int g_FlagsMade;
int g_RobotPickups;
int g_Captures;
int g_FlagEvents;
int g_ZoneOutputs;
int g_MostScore;
int g_ObjectiveLost;
float g_SpawnedAt[MAXPLAYERS + 1];
char g_LastWin[64];

public Plugin myinfo =
{
    name = "AOT Player Destruction test",
    author = "AOT contributors",
    description = "Bots-only in-game test of the robots' objective on pd_ maps",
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
    HookEvent("player_spawn", Event_Spawn);
    HookEntityOutput("func_capturezone", "OnCapture", OnZoneCapture);
    HookEntityOutput("func_capturezone", "OnCapTeam1_PD", OnZoneCapture);
    HookEntityOutput("func_capturezone", "OnCapTeam2_PD", OnZoneCapture);
}

// Off by default; what this test is for.
public void OnConfigsExecuted()
{
    ConVar cvar = FindConVar("aot_pd_rd_scoring");
    if (cvar != null)
    {
        cvar.IntValue = 1;
    }
    PrintToServer("[PDTEST] aot_pd_rd_scoring=%d", cvar != null ? cvar.IntValue : -1);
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
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    PrintToServer("[PDTEST] mission loaded map=%s mission=%s human_team=%d", map, popfile, AOT_GetHumanTeam());
    ServerCommand("tf_mvm_min_players_to_start 1");
}

// AOT prints its trace lines itself once a plugin listens. The test counts
// the loss to the banked points.
public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "aot_objective") && StrContains(detail, "objective=pd ") == 0 && StrContains(detail, "result=red_loses") != -1)
    {
        g_ObjectiveLost++;
    }
}

public void OnEntityCreated(int entity, const char[] classname)
{
    if (StrEqual(classname, "item_teamflag"))
    {
        g_FlagsMade++;
        RequestFrame(Frame_FlagMade, EntIndexToEntRef(entity));
    }
}

public void Frame_FlagMade(int ref)
{
    int flag = EntRefToEntIndex(ref);
    if (flag == INVALID_ENT_REFERENCE || !g_Wave)
    {
        return;
    }
    float origin[3];
    GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", origin);
    PrintToServer("[PDTEST] flag made %d type=%d team=%d pts=%d at %.0f,%.0f,%.0f", flag, GetEntProp(flag, Prop_Send, "m_nType"),
        GetEntProp(flag, Prop_Send, "m_iTeamNum"), Points(flag), origin[0], origin[1], origin[2]);
}

public void OnZoneCapture(const char[] output, int caller, int activator, float delay)
{
    g_ZoneOutputs++;
    PrintToServer("[PDTEST] zone %d OnCapture activator=%d robot=%d", caller, activator, IsRobot(activator));
}

public void Event_Spawn(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (client > 0)
    {
        g_SpawnedAt[client] = GetGameTime();
    }
}

public void Event_Wave(Event event, const char[] name, bool dontBroadcast)
{
    g_Wave = true;
    PrintToServer("[PDTEST] wave began wave=%d", Wave());
}

public void Event_WaveFailed(Event event, const char[] name, bool dontBroadcast)
{
    // TF2 sends it as the mission loads too, before any wave.
    if (!g_Wave)
    {
        PrintToServer("[PDTEST] wave failed before any wave (the mission loading): not counted");
        return;
    }
    g_Lost++;
    if (g_LostAt == 0)
    {
        g_LostAt = g_Ticks;
    }
    PrintToServer("[PDTEST] WAVE-FAILED wave=%d after %d s of wave", Wave(), g_WaveTicks);
}

public void Event_WaveComplete(Event event, const char[] name, bool dontBroadcast)
{
    PrintToServer("[PDTEST] wave complete wave=%d", Wave());
}

public void Event_RoundWin(Event event, const char[] name, bool dontBroadcast)
{
    g_RoundWins++;
    FormatEx(g_LastWin, sizeof(g_LastWin), "team=%d reason=%d", event.GetInt("team"), event.GetInt("winreason"));
    PrintToServer("[PDTEST] round win %s", g_LastWin);
}

public void Event_Flag(Event event, const char[] name, bool dontBroadcast)
{
    g_FlagEvents++;
    int client = event.GetInt("player");
    int type = event.GetInt("eventtype");
    if (type == 1 && IsRobot(client))
    {
        g_RobotPickups++;
    }
    if (type == 2)
    {
        g_Captures++;
    }
    PrintToServer("[PDTEST] flag event type=%d player=%d team=%d robot=%d", type, client,
        client >= 1 && client <= MaxClients && IsClientInGame(client) ? GetClientTeam(client) : -1, IsRobot(client));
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

int Points(int flag)
{
    return HasEntProp(flag, Prop_Send, "m_nPointValue") ? GetEntProp(flag, Prop_Send, "m_nPointValue") : -1;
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
    client = CreateFakeClient("PD Test");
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
            PrintToServer("[PDTEST] no mission yet after %d s", g_Ticks);
        }
        return Plugin_Continue;
    }
    int standIn = g_Ticks >= JOIN_AFTER ? StandIn() : 0;
    LowerMaxScore();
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
            PrintToServer("[PDTEST] no wave yet; starting the round");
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
    int every = GetCommandLineParamInt("-aot_pd_test_kill", 7);
    if (g_LostAt == 0 && standIn > 0 && every > 0 && g_WaveTicks % every == 0 && GameRules_GetRoundState() == RoundState_RoundRunning)
    {
        KillARobot(standIn);
    }
    TrackScore();
    if (g_WaveTicks % 10 == 0)
    {
        PrintState();
    }
    int limit = GetCommandLineParamInt("-aot_pd_test_seconds", 900);
    if ((g_LostAt != 0 && g_Ticks - g_LostAt >= 20) || g_WaveTicks >= limit)
    {
        Finish();
        return Plugin_Stop;
    }
    return Plugin_Continue;
}

// A robot out of its spawn dies by the stand-in's hand, as a human's kill
// would have it, so its pickup drops on the robots' way. Carriers are spared.
void KillARobot(int standIn)
{
    int candidates[MAXPLAYERS];
    int count;
    float now = GetGameTime();
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsRobot(client) && IsPlayerAlive(client) && now - g_SpawnedAt[client] >= KILL_ALIVE && !Carries(client)
            && !TF2_IsPlayerInCondition(client, TFCond_UberchargedHidden) && !TF2_IsPlayerInCondition(client, TFCond_Ubercharged))
        {
            candidates[count++] = client;
        }
    }
    if (count == 0)
    {
        return;
    }
    int robot = candidates[GetRandomInt(0, count - 1)];
    float origin[3];
    GetClientAbsOrigin(robot, origin);
    int health = GetClientHealth(robot);
    SDKHooks_TakeDamage(robot, standIn, standIn, float(health) * 4.0 + 1000.0, DMG_BULLET);
    if (!IsPlayerAlive(robot))
    {
        g_Kills++;
        PrintToServer("[PDTEST] killed robot %N at %.0f,%.0f,%.0f", robot, origin[0], origin[1], origin[2]);
    }
}

bool Carries(int client)
{
    int flag = GetEntPropEnt(client, Prop_Send, "m_hItem");
    return flag > MaxClients && IsValidEntity(flag);
}

void LowerMaxScore()
{
    int max = GetCommandLineParamInt("-aot_pd_test_max", 0);
    int logic = FindEntityByClassname(-1, "tf_logic_player_destruction");
    if (max <= 0 || logic == -1 || !HasEntProp(logic, Prop_Send, "m_nMaxPoints"))
    {
        return;
    }
    int had = GetEntProp(logic, Prop_Send, "m_nMaxPoints");
    if (had != max)
    {
        SetEntProp(logic, Prop_Send, "m_nMaxPoints", max);
        g_MaxSet++;
        if (g_MaxSet <= 3)
        {
            PrintToServer("[PDTEST] win score %d lowered to %d for the test", had, max);
        }
    }
}

int LogicInt(int logic, const char[] prop)
{
    return logic != -1 && HasEntProp(logic, Prop_Send, prop) ? GetEntProp(logic, Prop_Send, prop) : -1;
}

void TrackScore()
{
    int logic = FindEntityByClassname(-1, "tf_logic_player_destruction");
    int side = HumanSide() == view_as<int>(TFTeam_Red) ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
    int score = LogicInt(logic, side == view_as<int>(TFTeam_Blue) ? "m_nBlueScore" : "m_nRedScore");
    if (score > g_MostScore)
    {
        g_MostScore = score;
        PrintToServer("[PDTEST] robots' score now %d of %d", score, LogicInt(logic, "m_nMaxPoints"));
    }
}

void PrintState()
{
    int logic = FindEntityByClassname(-1, "tf_logic_player_destruction");
    PrintToServer("[PDTEST] STATE t=%d wave=%d blu=%d/%d red=%d/%d max=%d kills=%d flags_made=%d robot_pickups=%d captures=%d zone_outputs=%d robots=%d carriers=%d",
        g_WaveTicks, Wave(), LogicInt(logic, "m_nBlueScore"), LogicInt(logic, "m_nBlueTargetPoints"), LogicInt(logic, "m_nRedScore"),
        LogicInt(logic, "m_nRedTargetPoints"), LogicInt(logic, "m_nMaxPoints"), g_Kills, g_FlagsMade, g_RobotPickups, g_Captures,
        g_ZoneOutputs, CountRobots(false), CountRobots(true));
    PrintFlags();
    PrintZones();
}

int CountRobots(bool carriers)
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsRobot(client) && IsPlayerAlive(client) && (!carriers || Carries(client)))
        {
            count++;
        }
    }
    return count;
}

float NearestRobot(const float place[3])
{
    float nearest = -1.0;
    float origin[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsRobot(client) && IsPlayerAlive(client))
        {
            GetClientAbsOrigin(client, origin);
            float gap = GetVectorDistance(origin, place);
            if (nearest < 0.0 || gap < nearest)
            {
                nearest = gap;
            }
        }
    }
    return nearest;
}

void PrintFlags()
{
    char line[400];
    int count;
    int flag = -1;
    float origin[3];
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        count++;
        if (strlen(line) < 330)
        {
            GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", origin);
            Format(line, sizeof(line), "%s [%d type=%d team=%d st=%d own=%d off=%d pts=%d near=%.0f]", line, flag, GetEntProp(flag, Prop_Send, "m_nType"),
                GetEntProp(flag, Prop_Send, "m_iTeamNum"), GetEntProp(flag, Prop_Send, "m_nFlagStatus"), GetEntPropEnt(flag, Prop_Send, "m_hOwnerEntity"),
                GetEntProp(flag, Prop_Send, "m_bDisabled"), Points(flag), NearestRobot(origin));
        }
    }
    PrintToServer("[PDTEST] FLAGS n=%d%s", count, line);
}

void PrintZones()
{
    char line[256];
    int zone = -1;
    float mins[3], maxs[3], center[3];
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        GetEntPropVector(zone, Prop_Send, "m_vecMins", mins);
        GetEntPropVector(zone, Prop_Send, "m_vecMaxs", maxs);
        GetEntPropVector(zone, Prop_Data, "m_vecAbsOrigin", center);
        for (int axis = 0; axis < 3; axis++)
        {
            center[axis] += (mins[axis] + maxs[axis]) / 2.0;
        }
        Format(line, sizeof(line), "%s [%d team=%d off=%d near=%.0f]", line, zone, GetEntProp(zone, Prop_Send, "m_iTeamNum"),
            GetEntProp(zone, Prop_Data, "m_bDisabled"), NearestRobot(center));
    }
    PrintToServer("[PDTEST] ZONES%s", line);
}

void Finish()
{
    g_Done = true;
    PrintState();
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    bool ok = g_Lost > 0 && g_ObjectiveLost > 0;
    PrintToServer("[PDTEST] RESULT map=%s ok=%d wave_seconds=%d lost=%d objective_lost=%d round_wins=%d last_win=%s max_lowered=%d kills=%d flags_made=%d robot_pickups=%d captures=%d zone_outputs=%d most_score=%d flag_events=%d",
        map, ok, g_WaveTicks, g_Lost, g_ObjectiveLost, g_RoundWins, g_LastWin, g_MaxSet, g_Kills, g_FlagsMade, g_RobotPickups, g_Captures, g_ZoneOutputs, g_MostScore,
        g_FlagEvents);
    CreateTimer(3.0, Timer_Quit, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
