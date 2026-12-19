// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of PASS Time (#71, aot/goal_pass.inc), bots only, on a test
// server (sv_lan 1). Run by tools/goal-pass-lane.sh on a pass_ map:
//   - a stand-in bot joins the humans' side and readies up; it takes no
//     damage, so the wave is never lost for lack of defenders, and it never
//     touches the JACK itself;
//   - it prints every JACK event (picked up, knocked loose, caught, stolen,
//     scored) with the player's team and whether a robot did it, and every 10 s
//     the state ([PASSTEST] STATE): both scores, the win score, where the JACK
//     is and who carries it, the robots, the throws and passes AOT made;
//   - stopping a carrier: once a robot has carried the JACK 6 s, the stand-in
//     kills it, -aot_pass_test_stops times (default 1; 0 for none), as a
//     defender would; the JACK should come loose (pass_free) and the robots go
//     for it again;
//   - it ends (RESULT, then quit) 20 s after a wave was lost, or after
//     -aot_pass_test_seconds (default 900) of wave.
// -aot_pass_test_max <n> sets the win score (tf_passtime_scores_per_round) to
// n, so a short run can see the wave lost to it; without it the map's own.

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
#define STOP_AFTER 6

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
int g_RobotGets;
int g_RobotScores;
int g_OtherScores;
int g_Throws;
int g_Passes;
int g_Stops;
int g_FreesByRed;
int g_Catches;
int g_Carrier;
int g_CarriedSince;
char g_LastWin[64];

public Plugin myinfo =
{
    name = "AOT PASS Time test",
    author = "AOT contributors",
    description = "Bots-only in-game test of the robots' objective on pass_ maps",
    version = "1",
    url = ""
};

public void OnPluginStart()
{
    HookEvent("mvm_begin_wave", Event_Wave, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", Event_WaveFailed, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", Event_WaveComplete, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_win", Event_RoundWin);
    HookEvent("pass_get", Event_Pass);
    HookEvent("pass_free", Event_Pass);
    HookEvent("pass_score", Event_Pass);
    HookEvent("pass_pass_caught", Event_Pass);
    HookEvent("pass_ball_stolen", Event_Pass);
    HookEvent("pass_ball_blocked", Event_Pass);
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
    g_Carrier = 0;
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    PrintToServer("[PASSTEST] mission loaded map=%s mission=%s human_team=%d", map, popfile, AOT_GetHumanTeam());
    ServerCommand("tf_mvm_min_players_to_start 1");
}

// AOT prints its trace lines itself once a plugin listens; this counts them.
public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "aot_pass_throw"))
    {
        g_Throws++;
    }
    else if (StrEqual(kind, "aot_pass_pass"))
    {
        g_Passes++;
    }
}

public void Event_Wave(Event event, const char[] name, bool dontBroadcast)
{
    g_Wave = true;
    PrintToServer("[PASSTEST] wave began wave=%d", Wave());
}

public void Event_WaveFailed(Event event, const char[] name, bool dontBroadcast)
{
    if (!g_Wave)
    {
        // The mission's load resets the wave with a failure before any wave began.
        PrintToServer("[PASSTEST] wave reset before any wave began (not counted)");
        return;
    }
    g_Lost++;
    if (g_LostAt == 0)
    {
        g_LostAt = g_Ticks;
    }
    PrintToServer("[PASSTEST] WAVE-FAILED wave=%d after %d s of wave", Wave(), g_WaveTicks);
}

public void Event_WaveComplete(Event event, const char[] name, bool dontBroadcast)
{
    PrintToServer("[PASSTEST] wave complete wave=%d", Wave());
}

public void Event_RoundWin(Event event, const char[] name, bool dontBroadcast)
{
    g_RoundWins++;
    FormatEx(g_LastWin, sizeof(g_LastWin), "team=%d reason=%d", event.GetInt("team"), event.GetInt("winreason"));
    PrintToServer("[PASSTEST] round win %s", g_LastWin);
}

// Every JACK event, with who did it.
public void Event_Pass(Event event, const char[] name, bool dontBroadcast)
{
    int who;
    int other;
    if (StrEqual(name, "pass_get"))
    {
        who = event.GetInt("owner");
        g_RobotGets += IsRobot(who) ? 1 : 0;
    }
    else if (StrEqual(name, "pass_free"))
    {
        who = event.GetInt("owner");
        other = event.GetInt("attacker");
        g_FreesByRed += IsClient(other) && GetClientTeam(other) == view_as<int>(TFTeam_Red) ? 1 : 0;
    }
    else if (StrEqual(name, "pass_score"))
    {
        who = event.GetInt("scorer");
        other = event.GetInt("assister");
        if (IsRobot(who))
        {
            g_RobotScores++;
        }
        else
        {
            g_OtherScores++;
        }
    }
    else if (StrEqual(name, "pass_pass_caught"))
    {
        who = event.GetInt("passer");
        other = event.GetInt("catcher");
        g_Catches++;
    }
    else if (StrEqual(name, "pass_ball_stolen"))
    {
        who = event.GetInt("victim");
        other = event.GetInt("attacker");
    }
    else
    {
        who = event.GetInt("owner");
        other = event.GetInt("blocker");
    }
    PrintToServer("[PASSTEST] %s who=%d team=%d robot=%d other=%d team=%d robot=%d points=%d wave=%d t=%d", name, who, Team(who), IsRobot(who), other,
        Team(other), IsRobot(other), StrEqual(name, "pass_score") ? event.GetInt("points") : 0, Wave(), g_WaveTicks);
}

bool IsClient(int client)
{
    return client >= 1 && client <= MaxClients && IsClientInGame(client);
}

int Team(int client)
{
    return IsClient(client) ? GetClientTeam(client) : -1;
}

bool IsRobot(int client)
{
    return IsClient(client) && AOT_IsMissionBot(client) && GetClientTeam(client) != HumanSide();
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
    client = CreateFakeClient("PASS Test");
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
            PrintToServer("[PASSTEST] no mission yet after %d s", g_Ticks);
        }
        return Plugin_Continue;
    }
    int standIn = g_Ticks >= JOIN_AFTER ? StandIn() : 0;
    SetMaxScore();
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
            PrintToServer("[PASSTEST] no wave yet; starting the round");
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
    StopCarrier(standIn);
    if (g_WaveTicks % 10 == 0)
    {
        PrintState();
    }
    int limit = GetCommandLineParamInt("-aot_pass_test_seconds", 900);
    if ((g_LostAt != 0 && g_Ticks - g_LostAt >= 20) || g_WaveTicks >= limit)
    {
        Finish();
        return Plugin_Stop;
    }
    return Plugin_Continue;
}

void SetMaxScore()
{
    int max = GetCommandLineParamInt("-aot_pass_test_max", 0);
    ConVar scores = FindConVar("tf_passtime_scores_per_round");
    if (max <= 0 || scores == null || scores.IntValue == max)
    {
        return;
    }
    int had = scores.IntValue;
    scores.IntValue = max;
    g_MaxSet++;
    PrintToServer("[PASSTEST] win score %d set to %d for the test", had, max);
}

int Ball()
{
    int logic = FindEntityByClassname(-1, "passtime_logic");
    int ball = logic != -1 ? GetEntPropEnt(logic, Prop_Send, "m_hBall") : -1;
    return ball > MaxClients && IsValidEntity(ball) ? ball : -1;
}

int Carrier(int ball)
{
    int carrier = ball != -1 ? GetEntPropEnt(ball, Prop_Send, "m_hCarrier") : -1;
    return IsClient(carrier) && IsPlayerAlive(carrier) ? carrier : 0;
}

// A defender's stop: the stand-in kills a robot that has carried the JACK a while.
void StopCarrier(int standIn)
{
    int carrier = Carrier(Ball());
    if (carrier != g_Carrier)
    {
        g_Carrier = carrier;
        g_CarriedSince = g_WaveTicks;
    }
    if (carrier == 0 || !IsRobot(carrier) || standIn <= 0 || !IsPlayerAlive(standIn) || g_LostAt != 0
        || g_Stops >= GetCommandLineParamInt("-aot_pass_test_stops", 1) || g_WaveTicks - g_CarriedSince < STOP_AFTER)
    {
        return;
    }
    g_Stops++;
    float origin[3];
    GetClientAbsOrigin(carrier, origin);
    PrintToServer("[PASSTEST] STOP carrier=%d team=%d carried=%d s at=%.0f,%.0f,%.0f by=%d team=%d", carrier, GetClientTeam(carrier),
        g_WaveTicks - g_CarriedSince, origin[0], origin[1], origin[2], standIn, GetClientTeam(standIn));
    SDKHooks_TakeDamage(carrier, standIn, standIn, 100000.0, DMG_BULLET);
    PrintToServer("[PASSTEST] STOP result carrier_alive=%d ball_carrier=%d", IsPlayerAlive(carrier), Carrier(Ball()));
}

int Score(int team)
{
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "tf_team")) != -1)
    {
        if (GetEntProp(entity, Prop_Send, "m_iTeamNum") == team)
        {
            return GetEntProp(entity, Prop_Send, "m_nFlagCaptures");
        }
    }
    return -1;
}

int CountRobots()
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClient(client) && IsPlayerAlive(client) && IsRobot(client))
        {
            count++;
        }
    }
    return count;
}

void PrintState()
{
    int ball = Ball();
    int carrier = Carrier(ball);
    float origin[3];
    if (ball != -1)
    {
        GetEntPropVector(ball, Prop_Data, "m_vecAbsOrigin", origin);
    }
    ConVar scores = FindConVar("tf_passtime_scores_per_round");
    PrintToServer("[PASSTEST] STATE t=%d wave=%d blu=%d red=%d max=%d ball=%s at=%.0f,%.0f,%.0f carrier=%d team=%d robot=%d robots=%d gets=%d scores=%d other_scores=%d throws=%d passes=%d catches=%d stops=%d",
        g_WaveTicks, Wave(), Score(view_as<int>(TFTeam_Blue)), Score(view_as<int>(TFTeam_Red)), scores != null ? scores.IntValue : -1,
        ball == -1 ? "none" : (carrier != 0 ? "held" : ((GetEntProp(ball, Prop_Send, "m_fEffects") & 32) ? "out" : "free")), origin[0], origin[1], origin[2],
        carrier, Team(carrier), IsRobot(carrier), CountRobots(), g_RobotGets, g_RobotScores, g_OtherScores, g_Throws, g_Passes, g_Catches, g_Stops);
}

void Finish()
{
    g_Done = true;
    PrintState();
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[PASSTEST] RESULT map=%s wave_seconds=%d lost=%d round_wins=%d last_win=%s max_set=%d robot_gets=%d robot_scores=%d other_scores=%d throws=%d passes=%d catches=%d stops=%d frees_by_red=%d",
        map, g_WaveTicks, g_Lost, g_RoundWins, g_LastWin, g_MaxSet, g_RobotGets, g_RobotScores, g_OtherScores, g_Throws, g_Passes, g_Catches, g_Stops,
        g_FreesByRed);
    CreateTimer(3.0, Timer_Quit, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
