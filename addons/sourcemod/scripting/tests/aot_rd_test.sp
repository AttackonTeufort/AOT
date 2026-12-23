// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of Robot Destruction (#71, aot/goal_rd.inc), bots only, on a
// test server (sv_lan 1). Run by tools/goal-rd-lane.sh on an rd_ map:
//   - a stand-in bot joins the humans' side and readies up; it takes no
//     damage, so the wave is never lost for lack of defenders;
//   - while the wave runs it prints the map's Robot Destruction state every
//     10 s ([RDTEST] STATE): both scores, the win score, the map's robots of
//     each team (standing, shielded, health), the cores lying out, the
//     reactor flags, the damage the robots did to RED's robots and the cores
//     they touched;
//   - it ends (RESULT, then quit) 20 s after a wave was lost, or after
//     -aot_rd_test_seconds (default 900) of wave.
// -aot_rd_test_max <n> lowers the map's win score to n, so a short run can
// see the wave lost to it. RESULT ok=1: a running wave was lost and AOT said
// it was lost to the robots' cores (aot_objective objective=cores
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
float g_RobotDamage;
float g_OtherDamage;
int g_RobotTouches;
int g_FlagEvents;
int g_CoresMade;
int g_ObjectiveLost;
int g_MostScore;
char g_LastWin[64];

public Plugin myinfo =
{
    name = "AOT Robot Destruction test",
    author = "AOT contributors",
    description = "Bots-only in-game test of the robots' objective on rd_ maps",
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

// Off by default; what this test is for.
public void OnConfigsExecuted()
{
    ConVar cvar = FindConVar("aot_pd_rd_scoring");
    if (cvar != null)
    {
        cvar.IntValue = 1;
    }
    PrintToServer("[RDTEST] aot_pd_rd_scoring=%d", cvar != null ? cvar.IntValue : -1);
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
    PrintToServer("[RDTEST] mission loaded map=%s mission=%s human_team=%d", map, popfile, AOT_GetHumanTeam());
    ServerCommand("tf_mvm_min_players_to_start 1");
}

// AOT prints its trace lines itself once a plugin listens. The test counts
// the loss to the cores and the attackers' highest score.
public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "aot_objective") && StrContains(detail, "objective=cores ") == 0 && StrContains(detail, "result=red_loses") != -1)
    {
        g_ObjectiveLost++;
    }
    else if (StrEqual(kind, "aot_rd"))
    {
        int at = StrContains(detail, "score=");
        int score = at != -1 ? StringToInt(detail[at + 6]) : 0;
        if (score > g_MostScore)
        {
            g_MostScore = score;
        }
    }
}

public void OnEntityCreated(int entity, const char[] classname)
{
    if (StrEqual(classname, "tf_robot_destruction_robot"))
    {
        SDKHook(entity, SDKHook_OnTakeDamagePost, OnRdRobotDamaged);
    }
    else if (StrEqual(classname, "item_bonuspack"))
    {
        g_CoresMade++;
        SDKHook(entity, SDKHook_StartTouch, OnCoreTouched);
    }
}

public void OnRdRobotDamaged(int victim, int attacker, int inflictor, float damage, int damagetype)
{
    if (attacker >= 1 && attacker <= MaxClients && IsClientInGame(attacker) && AOT_IsMissionBot(attacker))
    {
        g_RobotDamage += damage;
    }
    else
    {
        g_OtherDamage += damage;
    }
}

public Action OnCoreTouched(int core, int other)
{
    if (other >= 1 && other <= MaxClients && IsClientInGame(other) && AOT_IsMissionBot(other) && GetClientTeam(other) != AOT_GetHumanTeam())
    {
        g_RobotTouches++;
    }
    return Plugin_Continue;
}

public void Event_Wave(Event event, const char[] name, bool dontBroadcast)
{
    g_Wave = true;
    PrintToServer("[RDTEST] wave began wave=%d", Wave());
}

public void Event_WaveFailed(Event event, const char[] name, bool dontBroadcast)
{
    // TF2 sends it as the mission loads too, before any wave.
    if (!g_Wave)
    {
        PrintToServer("[RDTEST] wave failed before any wave (the mission loading): not counted");
        return;
    }
    g_Lost++;
    if (g_LostAt == 0)
    {
        g_LostAt = g_Ticks;
    }
    PrintToServer("[RDTEST] WAVE-FAILED wave=%d after %d s of wave", Wave(), g_WaveTicks);
}

public void Event_WaveComplete(Event event, const char[] name, bool dontBroadcast)
{
    PrintToServer("[RDTEST] wave complete wave=%d", Wave());
}

public void Event_RoundWin(Event event, const char[] name, bool dontBroadcast)
{
    g_RoundWins++;
    FormatEx(g_LastWin, sizeof(g_LastWin), "team=%d reason=%d", event.GetInt("team"), event.GetInt("winreason"));
    PrintToServer("[RDTEST] round win %s", g_LastWin);
}

public void Event_Flag(Event event, const char[] name, bool dontBroadcast)
{
    g_FlagEvents++;
    int client = event.GetInt("player");
    PrintToServer("[RDTEST] flag event type=%d player=%d team=%d bot=%d", event.GetInt("eventtype"), client,
        client >= 1 && client <= MaxClients && IsClientInGame(client) ? GetClientTeam(client) : -1,
        client >= 1 && client <= MaxClients && IsClientInGame(client) && AOT_IsMissionBot(client));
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
    client = CreateFakeClient("RD Test");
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
            PrintToServer("[RDTEST] no mission yet after %d s", g_Ticks);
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
            PrintToServer("[RDTEST] no wave yet; starting the round");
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
    if (g_WaveTicks % 10 == 0)
    {
        PrintState();
    }
    int limit = GetCommandLineParamInt("-aot_rd_test_seconds", 900);
    if ((g_LostAt != 0 && g_Ticks - g_LostAt >= 20) || g_WaveTicks >= limit)
    {
        Finish();
        return Plugin_Stop;
    }
    return Plugin_Continue;
}

void LowerMaxScore()
{
    int max = GetCommandLineParamInt("-aot_rd_test_max", 0);
    int logic = FindEntityByClassname(-1, "tf_logic_robot_destruction");
    if (max <= 0 || logic == -1 || !HasEntProp(logic, Prop_Send, "m_nMaxPoints"))
    {
        return;
    }
    int had = GetEntProp(logic, Prop_Send, "m_nMaxPoints");
    if (had != max)
    {
        SetEntProp(logic, Prop_Send, "m_nMaxPoints", max);
        g_MaxSet++;
        PrintToServer("[RDTEST] win score %d lowered to %d for the test", had, max);
    }
}

int LogicInt(int logic, const char[] prop)
{
    return logic != -1 && HasEntProp(logic, Prop_Send, prop) ? GetEntProp(logic, Prop_Send, prop) : -1;
}

void PrintState()
{
    int logic = FindEntityByClassname(-1, "tf_logic_robot_destruction");
    PrintToServer("[RDTEST] STATE t=%d wave=%d blu=%d/%d red=%d/%d max=%d finale_blu=%.0f robot_dmg=%.0f other_dmg=%.0f cores_made=%d robot_touches=%d flag_events=%d robots=%d",
        g_WaveTicks, Wave(), LogicInt(logic, "m_nBlueScore"), LogicInt(logic, "m_nBlueTargetPoints"), LogicInt(logic, "m_nRedScore"),
        LogicInt(logic, "m_nRedTargetPoints"), LogicInt(logic, "m_nMaxPoints"),
        logic != -1 && HasEntProp(logic, Prop_Send, "m_flBlueFinaleEndTime") ? GetEntPropFloat(logic, Prop_Send, "m_flBlueFinaleEndTime") - GetGameTime() : -1.0,
        g_RobotDamage, g_OtherDamage, g_CoresMade, g_RobotTouches, g_FlagEvents, CountRobots());
    PrintRdRobots();
    PrintCores();
    PrintFlags();
}

int CountRobots()
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client) && GetClientTeam(client) != HumanSide())
        {
            count++;
        }
    }
    return count;
}

// The map's robots of each team: standing, shielded, and the health of RED's.
void PrintRdRobots()
{
    char red[256];
    int counts[4];
    int shielded[4];
    int robot = -1;
    float origin[3];
    while ((robot = FindEntityByClassname(robot, "tf_robot_destruction_robot")) != -1)
    {
        int team = GetEntProp(robot, Prop_Send, "m_iTeamNum") & 3;
        int health = GetEntProp(robot, Prop_Data, "m_iHealth");
        bool shield = HasEntProp(robot, Prop_Send, "m_bShielded") && GetEntProp(robot, Prop_Send, "m_bShielded") != 0;
        counts[team]++;
        if (shield)
        {
            shielded[team]++;
        }
        if (team == view_as<int>(TFTeam_Red) && strlen(red) < 200)
        {
            GetEntPropVector(robot, Prop_Data, "m_vecAbsOrigin", origin);
            Format(red, sizeof(red), "%s %d%s@%.0f,%.0f(%.0f)", red, health, shield ? "s" : "", origin[0], origin[1], NearestRobot(origin));
        }
    }
    PrintToServer("[RDTEST] RDROBOTS red=%d shielded=%d blu=%d shielded=%d hp@pos(nearest robot):%s", counts[2], shielded[2], counts[3], shielded[3], red);
}

float NearestRobot(const float place[3])
{
    float nearest = -1.0;
    float origin[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client) && GetClientTeam(client) != HumanSide())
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

void PrintCores()
{
    char line[256];
    int count;
    int core = -1;
    float origin[3];
    while ((core = FindEntityByClassname(core, "item_bonuspack")) != -1)
    {
        count++;
        if (strlen(line) < 200)
        {
            GetEntPropVector(core, Prop_Data, "m_vecAbsOrigin", origin);
            Format(line, sizeof(line), "%s t%d%s(%.0f)", line, GetEntProp(core, Prop_Send, "m_iTeamNum"),
                GetEntProp(core, Prop_Send, "m_fEffects") & 32 ? "h" : "", NearestRobot(origin));
        }
    }
    PrintToServer("[RDTEST] CORES n=%d team(nearest robot):%s", count, line);
}

void PrintFlags()
{
    char line[256];
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        char name[32];
        GetEntPropString(flag, Prop_Data, "m_iName", name, sizeof(name));
        int owner = GetEntPropEnt(flag, Prop_Send, "m_hOwnerEntity");
        Format(line, sizeof(line), "%s [%s type=%d team=%d status=%d owner=%d off=%d pts=%d]", line, name, GetEntProp(flag, Prop_Send, "m_nType"),
            GetEntProp(flag, Prop_Send, "m_iTeamNum"), GetEntProp(flag, Prop_Send, "m_nFlagStatus"), owner,
            GetEntProp(flag, Prop_Send, "m_bDisabled"), HasEntProp(flag, Prop_Send, "m_nPointValue") ? GetEntProp(flag, Prop_Send, "m_nPointValue") : -1);
    }
    PrintToServer("[RDTEST] FLAGS%s", line);
}

void Finish()
{
    g_Done = true;
    PrintState();
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    bool ok = g_Lost > 0 && g_ObjectiveLost > 0;
    PrintToServer("[RDTEST] RESULT map=%s ok=%d wave_seconds=%d lost=%d objective_lost=%d most_score=%d round_wins=%d last_win=%s max_lowered=%d robot_dmg=%.0f robot_touches=%d cores_made=%d",
        map, ok, g_WaveTicks, g_Lost, g_ObjectiveLost, g_MostScore, g_RoundWins, g_LastWin, g_MaxSet, g_RobotDamage, g_RobotTouches, g_CoresMade);
    CreateTimer(3.0, Timer_Quit, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
