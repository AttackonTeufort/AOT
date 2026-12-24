// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_PLAY_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_PLAY_INCLUDED

// The AOT host check: wave 1 played to its end, after the watch.
//  1. Objective (payload, control points the humans own at the start, and
//     the humans' intel on a CTF map): the robots alone, up to
//     PLAY_OBJECTIVE seconds, until they capture a point or the intel. The cart's travel and the doors that open within PLAY_GATE
//     seconds of a capture (the map's gates) are counted.
//  2. Win: the stand-in kills every robot and Tank of the wave, up to
//     PLAY_WIN seconds, until TF2 says the wave is complete. On King of the
//     Hill and Zombie Infection RED first holds out for HOLD_TIME (won.inc).
//  3. Wave 2: the stand-in readies, up to PLAY_WAVE2 seconds, until wave 2
//     begins. Nobody starts it by hand. On a payload map the robots push
//     the cart again (putback.inc), and on every map the objective is played
//     again (won.inc). Then wave 2 is restarted (restart.inc).
// One line a map:
//   [HOSTCHECK] PLAY map=<map> kind=<pl|ad|ctf|other> captured=<points the
//               robots took, or intel they captured> cart=<units> gates=<doors opened after a capture>
//               won=<0|1> wave2=<0|1> filler=<most bots at once that were
//               neither robots nor the stand-in> robots=<robots' team>
//               humans=<humans' team> killed=<robots the stand-in killed>
//               (wave2=-1: the mission has one wave, so winning it ends it)
//               attack= did= attack_won= next= (attack.inc)
// With the humans attacking as BLU, steps 1 and 2 are attack.inc's, and the
// robots the wave needs die first when it has support robots (required.inc).
// Included from aot_host_check.sp, which gives HumanSide(), StandIn() and
// StartWaveIcons(), and calls PlayWaveBegan(), PlaySawWaveBegin() and
// PlayTick() from its own wave event and tick.

#include "restart.inc"

#define PLAY_OBJECTIVE 180
#define PLAY_WIN 300
#define PLAY_WAVE2 90
// RED holds out this long before the robots are killed (won.inc).
#define HOLD_TIME 300
// Between waves, the cabinets are tried this long after the win: a payload
// map's round restarts first (payload.inc).
#define PLAY_CLOSETS_AFTER 8
#define PLAY_GATE 10.0
#define PLAY_MAX_TRAINS 4
#define PLAY_MAX_DOORS 256

int g_PlayStep;
int g_PlayTicks;
char g_PlayKind[8];
int g_Captured;
int g_Gates;
int g_Filler;
int g_Killed;
bool g_WaveWon;
int g_Wave2;
bool g_PlayArmed;
bool g_PlayHooked;
float g_LastCapture = -1000.0;
int g_Trains[PLAY_MAX_TRAINS] = {INVALID_ENT_REFERENCE, ...};
float g_TrainStart[PLAY_MAX_TRAINS][3];
float g_CartFar;
int g_Doors[PLAY_MAX_DOORS] = {INVALID_ENT_REFERENCE, ...};
int g_DoorState[PLAY_MAX_DOORS];
bool g_DoorCounted[PLAY_MAX_DOORS];

#include "required.inc"

void ResetPlay()
{
    if (!g_PlayHooked)
    {
        g_PlayHooked = true;
        HookEvent("teamplay_point_captured", Event_PlayCapture);
        HookEvent("teamplay_flag_event", Event_PlayFlag);
        HookEvent("mvm_wave_complete", Event_PlayWaveComplete);
    }
    g_PlayStep = 0;
    g_PlayTicks = 0;
    g_Captured = 0;
    g_Gates = 0;
    g_Filler = 0;
    g_Killed = 0;
    g_WaveWon = false;
    g_Wave2 = 0;
    g_PlayArmed = false;
    ResetAttack();
    ResetRequired();
    ResetRestart();
    ResetEnds();
    g_LastCapture = -1000.0;
    g_CartFar = 0.0;
    for (int i = 0; i < PLAY_MAX_TRAINS; i++)
    {
        g_Trains[i] = INVALID_ENT_REFERENCE;
    }
    for (int i = 0; i < PLAY_MAX_DOORS; i++)
    {
        g_Doors[i] = INVALID_ENT_REFERENCE;
    }
}

int RobotSide()
{
    return HumanSide() == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
}

// When wave 1 begins: the carts and doors as they stand, and the map's kind.
void PlayWaveBegan()
{
    g_PlayArmed = true;
    int count = NotePlayTrains();
    bool payload = count > 0;
    int humans = 0;
    int robots = 0;
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        int owner = GetEntProp(point, Prop_Send, "m_iTeamNum");
        // The defenders' points and the attackers'.
        humans += owner == DefendSide() ? 1 : 0;
        robots += owner != DefendSide() && owner >= 2 ? 1 : 0;
    }
    bool ctf = false;
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        ctf = ctf || (GetEntProp(flag, Prop_Send, "m_nType") == 0 && GetEntProp(flag, Prop_Send, "m_iTeamNum") == DefendSide());
    }
    strcopy(g_PlayKind, sizeof(g_PlayKind), payload ? "pl" : (humans > 0 && robots == 0 ? "ad" : (ctf ? "ctf" : "other")));
    SnapshotDoors();
    PayloadWaveBegan();
}

// The carts the round follows, not the map's other trains: Snowplow, Watergate
// and Turbine Winter have scenery trains with a watcher that is off, and
// Breadspace's first train is an elevator. The * is for pl_citadel, whose script
// makes its cart a func_tracktrain_advanced.
int NotePlayTrains()
{
    int count = 0;
    int train = -1;
    while ((train = FindEntityByClassname(train, "func_tracktrain*")) != -1 && count < PLAY_MAX_TRAINS)
    {
        if (!IsWatchedTrain(train))
        {
            continue;
        }
        g_Trains[count] = EntIndexToEntRef(train);
        GetEntPropVector(train, Prop_Data, "m_vecAbsOrigin", g_TrainStart[count]);
        count++;
    }
    return count;
}

void SnapshotDoors()
{
    int index = 0;
    int door = -1;
    while ((door = FindEntityByClassname(door, "func_door")) != -1 && index < PLAY_MAX_DOORS)
    {
        g_Doors[index] = EntIndexToEntRef(door);
        g_DoorState[index] = GetEntProp(door, Prop_Data, "m_toggle_state");
        g_DoorCounted[index] = false;
        index++;
    }
}

// TS_AT_TOP 0 and TS_GOING_UP 2 are open or opening; a door that was shut
// at the last look and opens within PLAY_GATE seconds of a capture is a gate.
void WatchDoors()
{
    bool afterCapture = GetGameTime() - g_LastCapture <= PLAY_GATE;
    for (int i = 0; i < PLAY_MAX_DOORS; i++)
    {
        int door = EntRefToEntIndex(g_Doors[i]);
        if (door == INVALID_ENT_REFERENCE)
        {
            continue;
        }
        int state = GetEntProp(door, Prop_Data, "m_toggle_state");
        bool wasShut = g_DoorState[i] == 1 || g_DoorState[i] == 3;
        bool isOpen = state == 0 || state == 2;
        if (afterCapture && wasShut && isOpen && !g_DoorCounted[i])
        {
            g_DoorCounted[i] = true;
            g_Gates += GetSelfDoor(door) != 0 ? 0 : 1;
            PrintGate(door);
        }
        g_DoorState[i] = state;
    }
}

void MeasureCart()
{
    for (int i = 0; i < PLAY_MAX_TRAINS; i++)
    {
        int train = EntRefToEntIndex(g_Trains[i]);
        if (train == INVALID_ENT_REFERENCE)
        {
            continue;
        }
        float now[3];
        GetEntPropVector(train, Prop_Data, "m_vecAbsOrigin", now);
        float distance = GetVectorDistance(now, g_TrainStart[i]);
        if (distance > g_CartFar)
        {
            g_CartFar = distance;
        }
    }
}

void CountFiller(int standIn)
{
    int filler = 0;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (client != standIn && IsClientInGame(client) && IsFakeClient(client) && !IsClientSourceTV(client) && GetClientTeam(client) >= 2 && !AOT_IsMissionBot(client))
        {
            filler++;
        }
    }
    if (filler > g_Filler)
    {
        g_Filler = filler;
    }
}

public void Event_PlayCapture(Event event, const char[] name, bool dontBroadcast)
{
    if (g_PlayArmed && event.GetInt("team") == RobotSide())
    {
        g_Captured++;
        g_LastCapture = GetGameTime();
        PayloadCaptured();
    }
}

// A robot captured the humans' intel (teamplay_flag_event 2: captured).
public void Event_PlayFlag(Event event, const char[] name, bool dontBroadcast)
{
    int client = event.GetInt("player");
    if (g_PlayArmed && event.GetInt("eventtype") == 2 && client >= 1 && client <= MaxClients && IsClientInGame(client) && GetClientTeam(client) == RobotSide())
    {
        g_Captured++;
        g_LastCapture = GetGameTime();
    }
}

public void Event_PlayWaveComplete(Event event, const char[] name, bool dontBroadcast)
{
    if (g_WaveWon)
    {
        WonAgain();
    }
    else if (g_PlayArmed)
    {
        g_WaveWon = true;
        WonFirst(StandIn());
        MoneyWaveWon();
        PayloadWaveWon();
    }
}

// From mvm_begin_wave: a wave that begins after wave 1 was won is wave 2.
void PlaySawWaveBegin()
{
    if (g_PlayStep == 3 && g_WaveWon)
    {
        int resource = FindEntityByClassname(-1, "tf_objective_resource");
        g_Wave2 = (resource == -1 || GetEntProp(resource, Prop_Send, "m_nMannVsMachineWaveCount") >= 2) ? 1 : 0;
        if (g_Wave2 == 1)
        {
            PutbackSawWave2();
            WonSawNextWave();
        }
    }
}

// Every second of the map once the mission loaded, before and in the watch.
void PlayTick(int standIn)
{
    CountFiller(standIn);
    if (g_PlayArmed)
    {
        MeasureCart();
        WatchDoors();
    }
}

// After the watch, instead of going straight to the icons. wave: wave 1 began.
void StartPlay(bool wave)
{
    if (!wave)
    {
        EndPlay();
        return;
    }
    g_PlayStep = (StrEqual(g_PlayKind, "pl") || StrEqual(g_PlayKind, "ad") || StrEqual(g_PlayKind, "ctf")) ? 1 : 2;
    if (IsAttackMode())
    {
        g_PlayStep = 4;
    }
    g_PlayTicks = 0;
    StartRequired();
    StartClosets("wave", StandIn());
    CreateTimer(1.0, Timer_Play, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_Play(Handle timer)
{
    int standIn = StandIn();
    g_PlayTicks++;
    PlayTick(standIn);
    if (g_PlayStep == 1)
    {
        // The objective: the robots alone, until a capture and its gates.
        DumpPoints(g_PlayTicks);
        bool settled = g_Captured > 0 && GetGameTime() - g_LastCapture > PLAY_GATE;
        if (settled || g_PlayTicks >= PLAY_OBJECTIVE || g_WaveWon)
        {
            g_PlayStep = 2;
            g_PlayTicks = 0;
        }
        return Plugin_Continue;
    }
    if (g_PlayStep == 4 || g_PlayStep == 5)
    {
        // Attacking: the robots alone, then the stand-in on BLU's objective.
        DumpPoints(g_PlayTicks);
        if (g_WaveWon)
        {
            g_PlayStep = 3;
            g_PlayTicks = 0;
        }
        else if (g_PlayStep == 4 && g_PlayTicks >= ATTACK_WATCH)
        {
            g_PlayStep = 5;
            g_PlayTicks = 0;
        }
        else if (g_PlayStep == 5 && g_PlayTicks == 1 && RequiredTick(standIn))
        {
            // Not on to the objective yet.
            g_PlayTicks = 0;
        }
        else if (g_PlayStep == 5 && g_PlayTicks >= ATTACK_OBJECTIVE)
        {
            return EndPlay();
        }
        else if (g_PlayStep == 5)
        {
            AttackOrKill(standIn, g_PlayTicks);
        }
        return Plugin_Continue;
    }
    if (g_PlayStep == 2)
    {
        if (g_WaveWon)
        {
            g_PlayStep = 3;
            g_PlayTicks = 0;
            return Plugin_Continue;
        }
        if (HoldTick(standIn, g_PlayTicks))
        {
            return Plugin_Continue;
        }
        if (g_PlayTicks >= PLAY_WIN + HOLD_TIME)
        {
            return EndPlay();
        }
        if (GameRules_GetRoundState() == RoundState_RoundRunning)
        {
            KillRobots(standIn);
        }
        else
        {
            ReadyStandIn(standIn);
        }
        return Plugin_Continue;
    }
    // Wave 2: the stand-in readies as a human presses F4, once the cabinets
    // were tried between waves.
    PayloadBetweenWaves();
    MoneyTick(g_PlayTicks);
    if (g_PlayTicks == PLAY_CLOSETS_AFTER)
    {
        StartClosets("between", standIn);
    }
    if (PutbackTick())
    {
        return Plugin_Continue;
    }
    if (WonTick(standIn))
    {
        return Plugin_Continue;
    }
    if (RestartTick(standIn, g_PlayTicks > PLAY_CLOSETS_AFTER && !ClosetBusy(), g_Wave2 == 1))
    {
        return Plugin_Continue;
    }
    if (g_PlayTicks <= PLAY_CLOSETS_AFTER || ClosetBusy())
    {
        return Plugin_Continue;
    }
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (resource != -1 && GetEntProp(resource, Prop_Send, "m_nMannVsMachineMaxWaveCount") <= 1)
    {
        g_Wave2 = -1;
    }
    if (g_Wave2 != 0 || g_PlayTicks >= PLAY_WAVE2)
    {
        return EndPlay();
    }
    ReadyStandIn(standIn);
    return Plugin_Continue;
}

void ReadyStandIn(int standIn)
{
    if (standIn > 0 && g_PlayTicks % 5 == 1)
    {
        if (!IsPlayerAlive(standIn))
        {
            TF2_RespawnPlayer(standIn);
        }
        FakeClientCommand(standIn, "tournament_player_readystate 1");
    }
}

// Every robot and Tank of the robots' side alive now, killed by the stand-in,
// or only those the wave waits for.
void KillRobots(int standIn, bool required = false)
{
    if (standIn <= 0)
    {
        return;
    }
    int robots = RobotSide();
    for (int client = 1; client <= MaxClients; client++)
    {
        if (client == standIn || !IsClientInGame(client) || !IsPlayerAlive(client) || !AOT_IsMissionBot(client) || GetClientTeam(client) != robots || (required && IsSupportRobot(client)))
        {
            continue;
        }
        SDKHooks_TakeDamage(client, standIn, standIn, float(GetClientHealth(client) + 100000), DMG_BULLET);
        if (IsPlayerAlive(client))
        {
            // An uber or a spawn shield takes no damage; a host would wait it out.
            ForcePlayerSuicide(client);
        }
        g_Killed++;
    }
    int tank = -1;
    while ((tank = FindEntityByClassname(tank, "tank_boss")) != -1)
    {
        SDKHooks_TakeDamage(tank, standIn, standIn, float(GetEntProp(tank, Prop_Data, "m_iHealth") + 100000), DMG_BULLET);
    }
}

Action EndPlay()
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[HOSTCHECK] PLAY map=%s kind=%s captured=%d cart=%.0f gates=%d won=%d wave2=%d filler=%d robots=%d humans=%d killed=%d attack=%d did=%s attack_won=%d next=%d",
        map, g_PlayKind, g_Captured, g_CartFar, g_Gates, g_WaveWon, g_Wave2, g_Filler, RobotSide(), HumanSide(), g_Killed,
        IsAttackMode(), g_AttackDid, g_AttackWon, g_AttackNext);
    PrintRequired(map);
    PrintPayload(map, g_Captured);
    PrintWon(map);
    PrintWaveCash(map);
    g_PlayStep = 0;
    StartWaveIcons();
    return Plugin_Stop;
}
