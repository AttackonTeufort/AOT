// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of Versus Saxton Hale (#71, aot/goal_vsh.inc), bots only
// (sv_lan 1), run by tools/goal-lane-win.sh (GOAL_MODE=vsh). A stand-in bot on
// the humans' side counts as a human (aot_test_human) and takes no damage. It
// kills each wave robot 4 s after it leaves its spawn room until the boss is
// due, so the wave gets there in minutes; robots after that are left alone.
//   -aot_vsh_test_lose 0 (default): the stand-in stays near the boss until it
//     saw every power (or AT_BOSS_MOST s), then kills it in a few blows. The
//     wave must end won. RESULT 10 s after it.
//   -aot_vsh_test_lose 1: first the stand-in stands by the boss and, after
//     WIPE_AFTER s, can be hurt: the boss must kill it and so wipe RED out (if
//     it has not in WIPE_NUDGE s, the test kills it with the boss as attacker
//     and says so); a boss that reaches RED's last area first loses the wave
//     too, and the wave played again tries the wipe again. Once a wave is
//     lost to a wipe, the stand-in stays in its spawn and the boss must walk
//     to RED's last area (after REACH_NUDGE s the test moves it there and says
//     so). RESULT 10 s after a wave is lost each way.
// RESULT also after -aot_vsh_test_seconds (default 600) of wave.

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
// A robot out of its spawn room this long is killed (until the boss is due).
#define KILL_AFTER 4
// The stand-in is put back by the boss when farther than this from it.
#define NEAR_BOSS 500.0
#define PLACE_AWAY 220.0
#define AT_BOSS_MOST 90
#define BLOWS 4
#define WIPE_AFTER 5
#define WIPE_NUDGE 25
#define REACH_NUDGE 180
#define END_AFTER 10

int g_StandIn;
int g_Ticks;
bool g_Mission;
bool g_Wave;
bool g_Forced;
bool g_Done;
int g_WaveTicks;
int g_Lose;
int g_Waves;
int g_OutAt[MAXPLAYERS + 1];
int g_Killed;
// This wave: the boss is due, the boss (userid), when it came (tick).
bool g_Due;
int g_BossUser;
int g_BossAt;
int g_BossHealth;
bool g_Vulnerable;
int g_VulnerableAt;
bool g_Nudged;
// The whole run.
int g_Bosses;
int g_BossTfMax;
int g_Jumps;
int g_Drops;
int g_Slams;
int g_Rages;
int g_Stunned;
int g_SlamHits;
int g_Minions;
int g_Downs;
int g_Completes;
int g_Fails;
int g_LostHale;
int g_LostWipe;
int g_Nudges;
int g_EndAt;
bool g_HasArea;
float g_Area[3];

public Plugin myinfo =
{
    name = "AOT VS Saxton Hale test",
    author = "AOT contributors",
    description = "Bots-only in-game test of the robot Hale boss on vsh_ maps",
    version = "1",
    url = ""
};

public void OnPluginStart()
{
    HookEvent("mvm_begin_wave", Event_Wave, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", Event_WaveComplete, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", Event_WaveFailed, EventHookMode_PostNoCopy);
    g_Lose = GetCommandLineParamInt("-aot_vsh_test_lose", 0);
}

public void OnMapStart()
{
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    PrintToServer("[VSHTEST] mission loaded map=%s mission=%s human_team=%d lose=%d", map, popfile, AOT_GetHumanTeam(), g_Lose);
    ServerCommand("tf_mvm_min_players_to_start 1");
}

#include "aot_vsh_test/trace.inc"

// ---- The wave ----------------------------------------------------------------------

public void Event_Wave(Event event, const char[] name, bool dontBroadcast)
{
    g_Wave = true;
    g_Waves++;
    g_Due = false;
    g_BossUser = 0;
    g_Vulnerable = false;
    PrintToServer("[VSHTEST] wave began wave=%d", Wave());
}

public void Event_WaveComplete(Event event, const char[] name, bool dontBroadcast)
{
    g_Completes++;
    PrintToServer("[VSHTEST] WAVE-COMPLETE wave=%d after %d s of wave bosses=%d downs=%d", Wave(), g_WaveTicks, g_Bosses, g_Downs);
    if (g_Lose == 0 && g_EndAt == 0)
    {
        g_EndAt = g_Ticks;
    }
    g_BossUser = 0;
}

public void Event_WaveFailed(Event event, const char[] name, bool dontBroadcast)
{
    // TF2 sends it as the mission loads too, before any wave.
    if (!g_Wave)
    {
        return;
    }
    g_Fails++;
    PrintToServer("[VSHTEST] WAVE-FAILED wave=%d after %d s of wave hale=%d wipe=%d nudges=%d", Wave(), g_WaveTicks, g_LostHale, g_LostWipe,
        g_Nudges);
    g_BossUser = 0;
    g_Vulnerable = false;
    if (g_Lose == 1 && g_LostWipe >= 1 && g_LostHale >= 1 && g_EndAt == 0)
    {
        g_EndAt = g_Ticks;
    }
}

int Wave()
{
    int objective = FindEntityByClassname(-1, "tf_objective_resource");
    return objective != -1 ? GetEntProp(objective, Prop_Send, "m_nMannVsMachineWaveCount") : 0;
}

bool IsWaveRunning()
{
    int objective = FindEntityByClassname(-1, "tf_objective_resource");
    return objective != -1 && GetEntProp(objective, Prop_Send, "m_bMannVsMachineBetweenWaves") == 0
        && GameRules_GetRoundState() == RoundState_RoundRunning;
}

int HumanSide()
{
    return AOT_GetHumanTeam() == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
}

bool IsRobot(int client)
{
    return client >= 1 && client <= MaxClients && IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client)
        && GetClientTeam(client) != HumanSide();
}

// ---- The stand-in ------------------------------------------------------------------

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
    client = CreateFakeClient("VSH Test");
    if (client <= 0)
    {
        return 0;
    }
    g_StandIn = GetClientUserId(client);
    // A human to AOT on either side, so RED has a human to wipe out.
    ServerCommand("aot_test_human #%d 1", g_StandIn);
    ServerExecute();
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
    if (g_Vulnerable)
    {
        return Plugin_Continue;
    }
    damage = 0.0;
    return Plugin_Handled;
}

// Somewhere beside the boss with room for a player and a clear view of it.
bool PlaceNear(int standIn, int boss)
{
    float origin[3];
    GetClientAbsOrigin(boss, origin);
    float mins[3] = { -24.0, -24.0, 0.0 };
    float maxs[3] = { 24.0, 24.0, 82.0 };
    float still[3];
    for (int i = 0; i < 8; i++)
    {
        float angle = float(i) * 3.14159 / 4.0;
        float spot[3];
        spot[0] = origin[0] + Cosine(angle) * PLACE_AWAY;
        spot[1] = origin[1] + Sine(angle) * PLACE_AWAY;
        spot[2] = origin[2] + 8.0;
        TR_TraceHullFilter(spot, spot, mins, maxs, MASK_PLAYERSOLID, NoPlayers, standIn);
        if (TR_DidHit() || TR_StartSolid())
        {
            continue;
        }
        float eye[3];
        float middle[3];
        eye = origin;
        eye[2] += 100.0;
        middle = spot;
        middle[2] += 40.0;
        TR_TraceRayFilter(eye, middle, MASK_SOLID_BRUSHONLY, RayType_EndPoint, NoPlayers, standIn);
        if (TR_DidHit())
        {
            continue;
        }
        TeleportEntity(standIn, spot, NULL_VECTOR, still);
        return true;
    }
    return false;
}

public bool NoPlayers(int entity, int contentsMask, any self)
{
    return entity > MaxClients;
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
        return Plugin_Continue;
    }
    int standIn = g_Ticks >= JOIN_AFTER ? StandIn() : 0;
    if (g_EndAt != 0 && g_Ticks - g_EndAt >= END_AFTER)
    {
        Finish();
        return Plugin_Stop;
    }
    if (!IsWaveRunning())
    {
        if (standIn > 0 && g_Ticks % 5 == 0)
        {
            if (!IsPlayerAlive(standIn))
            {
                TF2_RespawnPlayer(standIn);
            }
            FakeClientCommand(standIn, "tournament_player_readystate 1");
        }
        if (g_Ticks >= FORCE_AFTER && !g_Forced && !g_Wave)
        {
            g_Forced = true;
            PrintToServer("[VSHTEST] no wave yet; starting the round");
            GameRules_SetPropFloat("m_flRestartRoundTime", GetGameTime());
        }
        return Plugin_Continue;
    }
    g_WaveTicks++;
    // Dead and not meant to be (the wipe wants it to stay dead).
    if (standIn > 0 && !IsPlayerAlive(standIn) && !g_Vulnerable)
    {
        TF2_RespawnPlayer(standIn);
    }
    if (!g_Due && standIn > 0)
    {
        KillRobots(standIn);
    }
    int boss = GetClientOfUserId(g_BossUser);
    if (boss > 0 && IsPlayerAlive(boss) && standIn > 0)
    {
        WatchBoss(standIn, boss);
    }
    if (g_WaveTicks % 10 == 0)
    {
        PrintState(standIn, boss);
    }
    if (g_WaveTicks >= GetCommandLineParamInt("-aot_vsh_test_seconds", 600))
    {
        Finish();
        return Plugin_Stop;
    }
    return Plugin_Continue;
}

// Robots out of their spawn room for KILL_AFTER s die, the stand-in's kill.
void KillRobots(int standIn)
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsRobot(client))
        {
            g_OutAt[client] = 0;
            continue;
        }
        if (TF2_IsPlayerInCondition(client, TFCond_UberchargedHidden))
        {
            continue;
        }
        if (g_OutAt[client] == 0)
        {
            g_OutAt[client] = g_Ticks;
        }
        else if (g_Ticks - g_OutAt[client] >= KILL_AFTER)
        {
            g_OutAt[client] = 0;
            g_Killed++;
            SDKHooks_TakeDamage(client, standIn, standIn, 1000000.0, DMG_BULLET);
        }
    }
}

// Every second the boss lives.
void WatchBoss(int standIn, int boss)
{
    int age = g_Ticks - g_BossAt;
    bool reach = g_Lose == 1 && g_LostWipe > 0;
    if (reach)
    {
        // The stand-in keeps away: the boss walks to RED's last area.
        if (age >= REACH_NUDGE && !g_Nudged && g_HasArea)
        {
            g_Nudged = true;
            g_Nudges++;
            float from[3];
            GetClientAbsOrigin(boss, from);
            PrintToServer("[VSHTEST] NUDGE the boss did not reach RED's last area in %d s (%.0f units away); the test moves it there",
                age, GetVectorDistance(from, g_Area));
            TeleportEntity(boss, g_Area, NULL_VECTOR, NULL_VECTOR);
        }
        return;
    }
    float a[3];
    float b[3];
    GetClientAbsOrigin(standIn, a);
    GetClientAbsOrigin(boss, b);
    if (IsPlayerAlive(standIn) && GetVectorDistance(a, b) > NEAR_BOSS && !PlaceNear(standIn, boss) && age % 10 == 0)
    {
        PrintToServer("[VSHTEST] no room beside the boss at %.0f %.0f %.0f", b[0], b[1], b[2]);
    }
    if (g_Lose == 1)
    {
        if (!g_Vulnerable && age >= WIPE_AFTER)
        {
            g_Vulnerable = true;
            g_VulnerableAt = g_Ticks;
            PrintToServer("[VSHTEST] the stand-in can be hurt now: the boss must wipe RED out");
        }
        else if (g_Vulnerable && !g_Nudged && IsPlayerAlive(standIn) && g_Ticks - g_VulnerableAt >= WIPE_NUDGE)
        {
            g_Nudged = true;
            g_Nudges++;
            PrintToServer("[VSHTEST] NUDGE the boss did not kill the stand-in in %d s; the test kills it with the boss as attacker", WIPE_NUDGE);
            SDKHooks_TakeDamage(standIn, boss, boss, 100000.0, DMG_CLUB);
        }
        return;
    }
    bool seen = g_Jumps > 0 && g_Drops > 0 && g_Slams > 0 && g_Rages > 0;
    if (seen || age >= AT_BOSS_MOST)
    {
        PrintToServer("[VSHTEST] blow at the boss: health=%d of %d after %d s (powers seen=%d)", GetClientHealth(boss), g_BossHealth, age, seen);
        SDKHooks_TakeDamage(boss, standIn, standIn, float(g_BossHealth / BLOWS + 1), DMG_BULLET);
    }
}

void PrintState(int standIn, int boss)
{
    int robots;
    for (int client = 1; client <= MaxClients; client++)
    {
        robots += IsRobot(client) ? 1 : 0;
    }
    bool alive = boss > 0 && IsPlayerAlive(boss);
    PrintToServer("[VSHTEST] STATE t=%d wave=%d due=%d robots=%d killed=%d boss=%d health=%d stand_in_alive=%d jumps=%d drops=%d slams=%d rages=%d minions=%d",
        g_WaveTicks, Wave(), g_Due, robots, g_Killed, alive ? boss : 0, alive ? GetClientHealth(boss) : 0,
        standIn > 0 && IsPlayerAlive(standIn), g_Jumps, g_Drops, g_Slams, g_Rages, g_Minions);
}

void Finish()
{
    g_Done = true;
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    bool ok;
    if (g_Lose == 1)
    {
        ok = g_LostWipe >= 1 && g_LostHale >= 1;
    }
    else
    {
        ok = g_Bosses >= 1 && g_Jumps > 0 && g_Drops > 0 && g_Slams > 0 && g_Rages > 0 && g_Minions > 0 && g_Downs >= 1 && g_Completes >= 1;
    }
    PrintToServer("[VSHTEST] RESULT map=%s lose=%d ok=%d wave_seconds=%d waves=%d bosses=%d boss_health=%d tf_max=%d jumps=%d drops=%d slams=%d slam_hits=%d rages=%d stunned=%d minions=%d killed=%d downs=%d completes=%d fails=%d lost_hale=%d lost_wipe=%d nudges=%d",
        map, g_Lose, ok, g_WaveTicks, g_Waves, g_Bosses, g_BossHealth, g_BossTfMax, g_Jumps, g_Drops, g_Slams, g_SlamHits, g_Rages, g_Stunned,
        g_Minions, g_Killed, g_Downs, g_Completes, g_Fails, g_LostHale, g_LostWipe, g_Nudges);
    CreateTimer(3.0, Timer_Quit, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
