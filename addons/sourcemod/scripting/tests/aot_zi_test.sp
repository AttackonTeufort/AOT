// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of Zombie Infection (#71, aot/goal_zi.inc), bots only (sv_lan 1),
// run by tools/goal-lane-win.sh (GOAL_MODE=zi). Three stand-in bots play as
// humans on RED (aot_test_human) and take no damage but the test's own kills.
// The play mode is -aot_zi_test_mode (default mixed; team mode plays the map
// plain). Each wave has a plan:
//   - loss: the stand-ins are killed one by one; the first two must join BLU,
//     alive, with melee only, and the last one loses the wave;
//   - clear: one stand-in is killed and joins BLU, then the test kills every
//     robot until the wave is won (by the robots, or by the clock if they
//     could not all be killed in time);
//   - timer: one stand-in is killed and joins BLU, and the wave runs out the
//     map's infection timer.
// After every wave the infected must be back on RED ([ZITEST] BACK-ON-RED).
// RESULT, then quit, once a loss, a win by the robots and a win by the clock
// were seen, or after -aot_zi_test_seconds (default 600) s of mission.

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <tf2>
#include <tf2_stocks>
#include <aot>

#define JOIN_AFTER 10
#define FORCE_AFTER 60
#define STAND_INS 3
// Seconds into a wave of each kill, and the look at the killed one after it.
#define FIRST_KILL 8
#define KILL_GAP 10
#define LOOK_AFTER 4
// Seconds after a wave's end of the look at who is back on RED.
#define RED_LOOK_AFTER 6
// Clear waves tried before the test settles for the clock.
#define CLEAR_TRIES 2

#define PLAN_LOSS 0
#define PLAN_CLEAR 1
#define PLAN_TIMER 2

char g_PlanName[][] = { "loss", "clear", "timer" };
int g_StandIn[STAND_INS];
TFClassType g_Class[STAND_INS] = { TFClass_Spy, TFClass_Engineer, TFClass_Soldier };
bool g_InfectedThisWave[STAND_INS];
int g_Ticks;
bool g_Mission;
bool g_Wave;
bool g_Done;
bool g_Killing;
int g_WaveTicks;
int g_BetweenTicks;
int g_Plan;
int g_Waves;
int g_ClearTries;
int g_RedLookAt;
bool g_LostTrace;
// What the traces and events said.
int g_Infections;
int g_Melee;
int g_Cures;
int g_ZiLost;
int g_ObjectiveZi;
int g_WonByTimer;
int g_WonByRobots;
int g_Off;
int g_LostByInfection;
// What the test saw itself.
int g_Kills;
int g_OnBlu;
int g_MeleeOnly;
int g_LastStayedRed;
int g_BackOnRed;
int g_NotBackOnRed;
int g_RobotsKilled;
char g_Mode[16];

public Plugin myinfo =
{
    name = "AOT Zombie Infection test",
    author = "AOT contributors",
    description = "Bots-only in-game test of Zombie Infection on zi_ maps",
    version = "1",
    url = ""
};

public void OnPluginStart()
{
    HookEvent("mvm_begin_wave", Event_Wave, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", Event_WaveEnd, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", Event_WaveEnd, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_win", Event_RoundWin);
}

public void OnMapStart()
{
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

// The play mode, set after the configs (aot.cfg says team), as AOT reads aot_mode then.
public void OnConfigsExecuted()
{
    GetCommandLineParam("-aot_zi_test_mode", g_Mode, sizeof(g_Mode), "mixed");
    FindConVar("aot_mode").SetString(g_Mode);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    GetCommandLineParam("-aot_zi_test_mode", g_Mode, sizeof(g_Mode), "mixed");
    AOT_SetMode(StrEqual(g_Mode, "defend") ? AOT_Mode_Defend : (StrEqual(g_Mode, "team") ? AOT_Mode_Team : AOT_Mode_Mixed));
    PrintToServer("[ZITEST] mission loaded map=%s mission=%s mode=%s", map, popfile, g_Mode);
    ServerCommand("tf_mvm_min_players_to_start 1");
}

// AOT prints its trace lines itself once a plugin listens; the test counts
// Zombie Infection's.
public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    bool won = StrEqual(kind, "aot_zi_won");
    g_Infections += view_as<int>(StrEqual(kind, "aot_zi_infect"));
    g_Melee += view_as<int>(StrEqual(kind, "aot_zi_melee"));
    g_Cures += view_as<int>(StrEqual(kind, "aot_zi_cure"));
    g_Off += view_as<int>(StrEqual(kind, "aot_zi_off"));
    g_WonByTimer += view_as<int>(won && StrContains(detail, "by=timer") == 0);
    g_WonByRobots += view_as<int>(won && StrContains(detail, "by=robots") == 0);
    g_ObjectiveZi += view_as<int>(StrEqual(kind, "aot_objective") && StrContains(detail, "objective=zi ") == 0
        && StrContains(detail, "result=red_loses") != -1);
    if (StrEqual(kind, "aot_zi_lost"))
    {
        g_ZiLost++;
        g_LostTrace = true;
    }
}

// ---- Waves -------------------------------------------------------------------------

public void Event_Wave(Event event, const char[] name, bool dontBroadcast)
{
    g_Wave = true;
    g_WaveTicks = 0;
    g_BetweenTicks = 0;
    g_LostTrace = false;
    g_Waves++;
    LookBackOnRed("wave_begin");
    if (g_ZiLost == 0)
    {
        g_Plan = PLAN_LOSS;
    }
    else if (g_WonByRobots == 0 && g_ClearTries < CLEAR_TRIES)
    {
        g_Plan = PLAN_CLEAR;
        g_ClearTries++;
    }
    else
    {
        g_Plan = PLAN_TIMER;
    }
    PrintToServer("[ZITEST] wave began wave=%d plan=%s red=%d", Wave(), g_PlanName[g_Plan], CountTeam(view_as<int>(TFTeam_Red), false));
}

// A won wave, or a lost one. A won wave's jump to the next one says "wave
// failed" too; that one comes after the end and is not counted.
public void Event_WaveEnd(Event event, const char[] name, bool dontBroadcast)
{
    if (g_Wave)
    {
        EndWave(name);
    }
}

public void Event_RoundWin(Event event, const char[] name, bool dontBroadcast)
{
    int team = event.GetInt("team");
    PrintToServer("[ZITEST] round win team=%d reason=%d in_wave=%d zi_lost=%d", team, event.GetInt("winreason"), g_Wave, g_LostTrace);
    if (g_Wave && team == view_as<int>(TFTeam_Blue) && g_LostTrace)
    {
        g_LostByInfection++;
    }
    if (g_Wave)
    {
        EndWave(name);
    }
}

void EndWave(const char[] why)
{
    g_Wave = false;
    g_RedLookAt = g_Ticks + RED_LOOK_AFTER;
    PrintToServer("[ZITEST] WAVE-END wave=%d plan=%s by=%s after %d s kills=%d robots_killed=%d", Wave(), g_PlanName[g_Plan], why, g_WaveTicks, g_Kills,
        g_RobotsKilled);
}

// The stand-ins infected in the last wave, back on RED.
void LookBackOnRed(const char[] when)
{
    for (int i = 0; i < STAND_INS; i++)
    {
        int client = GetClientOfUserId(g_StandIn[i]);
        bool infected = g_InfectedThisWave[i];
        g_InfectedThisWave[i] = false;
        if (!infected || client <= 0)
        {
            continue;
        }
        bool ok = GetClientTeam(client) == view_as<int>(TFTeam_Red);
        if (ok)
        {
            g_BackOnRed++;
        }
        else
        {
            g_NotBackOnRed++;
        }
        PrintToServer("[ZITEST] BACK-ON-RED stand-in %d (%s) team=%d alive=%d ok=%d", i, when, GetClientTeam(client), IsPlayerAlive(client), ok);
    }
}

int Wave()
{
    int objective = FindEntityByClassname(-1, "tf_objective_resource");
    return objective != -1 ? GetEntProp(objective, Prop_Send, "m_nMannVsMachineWaveCount") : 0;
}

int CountTeam(int team, bool aliveOnly)
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && GetClientTeam(client) == team && (!aliveOnly || IsPlayerAlive(client)))
        {
            count++;
        }
    }
    return count;
}

bool IsRobot(int client)
{
    return IsClientInGame(client) && AOT_IsMissionBot(client) && GetClientTeam(client) == view_as<int>(TFTeam_Blue);
}

// ---- The stand-ins -----------------------------------------------------------------

int StandIn(int i)
{
    int client = GetClientOfUserId(g_StandIn[i]);
    if (client > 0 && IsClientInGame(client))
    {
        return client;
    }
    ServerCommand("mp_idledealmethod 0");
    char name[32];
    FormatEx(name, sizeof(name), "ZI Test %d", i + 1);
    client = CreateFakeClient(name);
    if (client <= 0)
    {
        return 0;
    }
    g_StandIn[i] = GetClientUserId(client);
    ServerCommand("aot_test_human #%d 1", g_StandIn[i]);
    ServerExecute();
    ChangeClientTeam(client, view_as<int>(TFTeam_Red));
    TF2_SetPlayerClass(client, g_Class[i], false, true);
    TF2_RespawnPlayer(client);
    SDKHook(client, SDKHook_OnTakeDamage, OnStandInDamage);
    return client;
}

public Action OnStandInDamage(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    if (g_Killing)
    {
        return Plugin_Continue;
    }
    damage = 0.0;
    return Plugin_Handled;
}

void Kill(int i)
{
    int client = GetClientOfUserId(g_StandIn[i]);
    if (client <= 0 || !IsPlayerAlive(client) || GetClientTeam(client) != view_as<int>(TFTeam_Red))
    {
        PrintToServer("[ZITEST] KILL stand-in %d skipped: team=%d alive=%d", i, client > 0 ? GetClientTeam(client) : -1, client > 0 && IsPlayerAlive(client));
        return;
    }
    g_Kills++;
    PrintToServer("[ZITEST] KILL stand-in %d at %d s of wave red_humans=%d", i, g_WaveTicks, CountTeam(view_as<int>(TFTeam_Red), false));
    g_Killing = true;
    ForcePlayerSuicide(client);
    g_Killing = false;
}

// A killed stand-in: on BLU, alive, melee only; the last one stays on RED.
void Look(int i, bool last)
{
    int client = GetClientOfUserId(g_StandIn[i]);
    if (client <= 0)
    {
        return;
    }
    int team = GetClientTeam(client);
    if (last)
    {
        bool stayed = team == view_as<int>(TFTeam_Red);
        g_LastStayedRed += view_as<int>(stayed);
        PrintToServer("[ZITEST] LAST stand-in %d team=%d alive=%d stayed_red=%d in_wave=%d", i, team, IsPlayerAlive(client), stayed, g_Wave);
        return;
    }
    int primary = GetPlayerWeaponSlot(client, TFWeaponSlot_Primary);
    int secondary = GetPlayerWeaponSlot(client, TFWeaponSlot_Secondary);
    int melee = GetPlayerWeaponSlot(client, TFWeaponSlot_Melee);
    int active = GetEntPropEnt(client, Prop_Send, "m_hActiveWeapon");
    bool restricted = TF2_IsPlayerInCondition(client, TFCond_RestrictToMelee);
    bool onBlu = team == view_as<int>(TFTeam_Blue) && IsPlayerAlive(client);
    bool meleeOnly = onBlu && primary == -1 && secondary == -1 && melee != -1 && active == melee && restricted;
    if (onBlu)
    {
        g_OnBlu++;
        g_InfectedThisWave[i] = true;
    }
    if (meleeOnly)
    {
        g_MeleeOnly++;
    }
    PrintToServer("[ZITEST] INFECTED stand-in %d team=%d alive=%d class=%d primary=%d secondary=%d melee=%d active_is_melee=%d restrict_cond=%d on_blu=%d melee_only=%d",
        i, team, IsPlayerAlive(client), view_as<int>(TF2_GetPlayerClass(client)), primary, secondary, melee, active == melee && melee != -1, restricted,
        onBlu, meleeOnly);
}

// Every second of a clear wave: the robots and Tanks die, killed by a stand-in
// still on RED (aot_host_check's way).
void KillRobots()
{
    int killer = -1;
    for (int i = STAND_INS - 1; i >= 0 && killer == -1; i--)
    {
        int client = GetClientOfUserId(g_StandIn[i]);
        if (client > 0 && IsPlayerAlive(client) && GetClientTeam(client) == view_as<int>(TFTeam_Red))
        {
            killer = client;
        }
    }
    if (killer == -1)
    {
        return;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsRobot(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        SDKHooks_TakeDamage(client, killer, killer, float(GetClientHealth(client) + 100000), DMG_BULLET);
        if (IsPlayerAlive(client))
        {
            // An uber or a spawn shield takes no damage.
            ForcePlayerSuicide(client);
        }
        g_RobotsKilled++;
    }
    int tank = -1;
    while ((tank = FindEntityByClassname(tank, "tank_boss")) != -1)
    {
        SDKHooks_TakeDamage(tank, killer, killer, float(GetEntProp(tank, Prop_Data, "m_iHealth") + 100000), DMG_BULLET);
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
        return Plugin_Continue;
    }
    bool ready = g_Ticks >= JOIN_AFTER;
    if (ready)
    {
        for (int i = 0; i < STAND_INS; i++)
        {
            StandIn(i);
        }
    }
    if (g_RedLookAt != 0 && g_Ticks >= g_RedLookAt)
    {
        g_RedLookAt = 0;
        LookBackOnRed("after_wave");
    }
    if (g_ZiLost > 0 && g_WonByRobots > 0 && g_WonByTimer > 0 && !g_Wave && g_RedLookAt == 0)
    {
        Finish();
        return Plugin_Stop;
    }
    if (g_Ticks >= GetCommandLineParamInt("-aot_zi_test_seconds", 600))
    {
        Finish();
        return Plugin_Stop;
    }
    if (!g_Wave)
    {
        Between(ready);
        return Plugin_Continue;
    }
    g_WaveTicks++;
    InWave();
    return Plugin_Continue;
}

// Between waves: the stand-ins on RED, alive and ready.
void Between(bool ready)
{
    g_BetweenTicks++;
    if (!ready || g_Ticks % 5 != 0)
    {
        return;
    }
    for (int i = 0; i < STAND_INS; i++)
    {
        int client = GetClientOfUserId(g_StandIn[i]);
        if (client <= 0)
        {
            continue;
        }
        // Not before the look at who came back (LookBackOnRed).
        if (g_RedLookAt == 0 && GetClientTeam(client) != view_as<int>(TFTeam_Red))
        {
            PrintToServer("[ZITEST] stand-in %d is on team %d between waves; back to RED", i, GetClientTeam(client));
            ChangeClientTeam(client, view_as<int>(TFTeam_Red));
        }
        if (!IsPlayerAlive(client))
        {
            TF2_RespawnPlayer(client);
        }
        FakeClientCommand(client, "tournament_player_readystate 1");
    }
    if (g_BetweenTicks >= FORCE_AFTER && g_BetweenTicks % FORCE_AFTER < 5)
    {
        PrintToServer("[ZITEST] no wave yet after %d s; starting the round", g_BetweenTicks);
        GameRules_SetPropFloat("m_flRestartRoundTime", GetGameTime());
    }
}

void InWave()
{
    int t = g_WaveTicks;
    int last = g_Plan == PLAN_LOSS ? STAND_INS - 1 : 0;
    for (int i = 0; i <= last; i++)
    {
        int at = FIRST_KILL + i * KILL_GAP;
        if (t == at)
        {
            Kill(i);
        }
        else if (t == at + LOOK_AFTER)
        {
            Look(i, g_Plan == PLAN_LOSS && i == last);
        }
    }
    if (g_Plan == PLAN_CLEAR && t > FIRST_KILL + LOOK_AFTER)
    {
        KillRobots();
    }
    if (t % 15 == 0)
    {
        PrintToServer("[ZITEST] STATE t=%d wave=%d plan=%s red=%d red_alive=%d blu=%d blu_alive=%d infections=%d robots_killed=%d",
            t, Wave(), g_PlanName[g_Plan], CountTeam(view_as<int>(TFTeam_Red), false), CountTeam(view_as<int>(TFTeam_Red), true),
            CountTeam(view_as<int>(TFTeam_Blue), false), CountTeam(view_as<int>(TFTeam_Blue), true), g_Infections, g_RobotsKilled);
    }
}

void Finish()
{
    g_Done = true;
    LookBackOnRed("finish");
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    bool ok = g_Infections > 0 && g_OnBlu > 0 && g_MeleeOnly == g_OnBlu && g_LostByInfection > 0 && g_LastStayedRed > 0 && g_WonByTimer > 0
        && g_WonByRobots > 0 && g_BackOnRed > 0 && g_NotBackOnRed == 0;
    PrintToServer("[ZITEST] RESULT map=%s mode=%s ok=%d waves=%d kills=%d infections=%d on_blu=%d melee_only=%d melee_traces=%d lost_by_infection=%d zi_lost=%d objective_zi=%d last_stayed_red=%d won_by_timer=%d won_by_robots=%d clear_tries=%d robots_killed=%d cures=%d back_on_red=%d not_back_on_red=%d plain=%d seconds=%d",
        map, g_Mode, ok, g_Waves, g_Kills, g_Infections, g_OnBlu, g_MeleeOnly, g_Melee, g_LostByInfection, g_ZiLost, g_ObjectiveZi, g_LastStayedRed,
        g_WonByTimer, g_WonByRobots, g_ClearTries, g_RobotsKilled, g_Cures, g_BackOnRed, g_NotBackOnRed, g_Off, g_Ticks);
    CreateTimer(3.0, Timer_Quit, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
