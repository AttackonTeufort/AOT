// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_WALK_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_WALK_INCLUDED

// The AOT host check: a mission played wave after wave with the humans
// attacking as BLU, to see what the map itself gives each wave: its round
// timer, its respawn times, its stages and the cart's track for a Tank
// (AOT's attack_timer.inc, attack_stages.inc, tank_live.inc). Runs after
// ends.inc, on the same server option. One wave more than the map has stages,
// at least WALK_WAVES:
//   - WALK_LOOK seconds into a wave one line says what is there:
//   [HOSTCHECK] WALKWAVE map=<map> wave=<n> try=<n> points=<the control
//               points in play> base=<RED's last one> timer=<the timer on the
//               HUD, or koth or none> total=<its full time> left=<now>
//               respawn=<BLU's wave time>/<RED's> robots=<RED robots
//               spawned> far=<of them, away from RED's spawn points in use>
//               blu=<how far from BLU's spawn points in use the stand-in
//               spawned> cart=<from the cart to the first point in play, -1
//               without one> doors=<opened since the wave began>
//   - the stand-in dies once and waits for the map's respawn:
//   [HOSTCHECK] WALKRESPAWN map=<map> wave=<n> seconds=<until it is alive>
//   - wave 2's first try is lost on purpose: the timer is set to WALK_LOSE
//     seconds. The same wave must come back, on the same stage;
//   - a payload wave with a Tank is the Tank's (walk_tank.inc). In the others
//     the stand-in takes RED's points the way a player does: it stands on the
//     point, or at the cart, and TF2 does the rest.
//   [HOSTCHECK] WALKEND map=<map> wave=<n> try=<n> end=<won|lost|late>
//               by=<capture|owner|tank|expired> seconds=<the wave took>
//               added=<seconds the map added to the timer>
//   [HOSTCHECK] WALKDONE map=<map> waves=<played> stages=<the map's>
// Included from ends.inc.

#define WALK_WAVES 3
#define WALK_LOOK 10
#define WALK_LOSE 8
#define WALK_READY_WAIT 150
#define WALK_WAVE_WAIT 620
#define WALK_RESPAWN_WAIT 60
// Seconds on the objective before the points change hands by SetOwner.
#define WALK_CAPTURE_WAIT 300
#define WALK_NEAR 700.0
#define WALK_ROBOTS_OFF 700.0

// 0 not run, 1 ready up, 2 look, 3 dead, 4 play, 5 lose, 6 done.
int g_WalkStep;
int g_WalkTicks;
int g_WalkWave;
int g_WalkTry;
int g_WalkPlayed;
int g_WalkGoal;
int g_WalkRobots;
int g_WalkFar;
int g_WalkAdded;
bool g_WalkBegan;
bool g_WalkWon;
bool g_WalkLost;
float g_WalkBeganAt;
float g_WalkDiedAt;
char g_WalkBy[12];

#include "walk_look.inc"
#include "walk_tank.inc"

void ResetWalk()
{
    static bool hooked = false;
    if (!hooked)
    {
        hooked = true;
        HookEvent("mvm_begin_wave", Event_WalkBegin, EventHookMode_PostNoCopy);
        HookEvent("mvm_wave_complete", Event_WalkWon, EventHookMode_PostNoCopy);
        HookEvent("mvm_wave_failed", Event_WalkFailed);
        HookEvent("player_spawn", Event_WalkSpawn);
        HookEvent("teamplay_timer_time_added", Event_WalkTime);
    }
    g_WalkStep = 0;
    ResetWalkTank();
}

public void Event_WalkBegin(Event event, const char[] name, bool dontBroadcast)
{
    g_WalkBegan = true;
    g_WalkBeganAt = GetGameTime();
    g_WalkRobots = 0;
    g_WalkFar = 0;
    g_WalkAdded = 0;
    if (g_WalkStep == 1)
    {
        SnapshotDoors();
    }
}

public void Event_WalkWon(Event event, const char[] name, bool dontBroadcast)
{
    g_WalkWon = true;
}

public void Event_WalkFailed(Event event, const char[] name, bool dontBroadcast)
{
    g_WalkLost = g_WalkLost || !dontBroadcast;
}

public void Event_WalkTime(Event event, const char[] name, bool dontBroadcast)
{
    g_WalkAdded += event.GetInt("seconds_added");
}

public void Event_WalkSpawn(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (g_WalkStep >= 1 && client > 0 && AOT_IsMissionBot(client) && GetGameTime() - g_WalkBeganAt < float(WALK_LOOK))
    {
        RequestFrame(Frame_WalkRobot, GetClientUserId(client));
    }
}

void Frame_WalkRobot(int userid)
{
    int client = GetClientOfUserId(userid);
    if (client > 0 && IsClientInGame(client) && IsPlayerAlive(client))
    {
        g_WalkRobots++;
        g_WalkFar += SpawnDistance(client, RobotSide()) > WALK_NEAR ? 1 : 0;
    }
}

// From EndEnds' reload: true while this runs; it calls LeaveMap when done.
bool StartWalk()
{
    if (g_WalkStep != 0 || !IsAttackMode() || !FindCommandLineParam("-aot_host_check_ends"))
    {
        return false;
    }
    int stages = 0;
    int round = -1;
    while ((round = FindEntityByClassname(round, "team_control_point_round")) != -1)
    {
        stages++;
    }
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    int most = GetEntProp(resource, Prop_Send, "m_nMannVsMachineMaxWaveCount");
    g_WalkGoal = stages + 1 > WALK_WAVES ? stages + 1 : WALK_WAVES;
    // The last wave ends the mission: ends.inc had it.
    g_WalkGoal = g_WalkGoal > most - 1 ? most - 1 : g_WalkGoal;
    g_WalkPlayed = 0;
    g_WalkWave = 0;
    g_WalkTry = 0;
    if (g_WalkGoal < 1)
    {
        return false;
    }
    NextWalkWave();
    CreateTimer(1.0, Timer_Walk, stages, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
    return true;
}

void NextWalkWave()
{
    g_WalkStep = 1;
    g_WalkTicks = 0;
    g_WalkBegan = false;
    g_WalkWon = false;
    g_WalkLost = false;
    strcopy(g_WalkBy, sizeof(g_WalkBy), "none");
    ResetAttack();
    ResetWalkTank();
}

void SetWalkStep(int step)
{
    g_WalkStep = step;
    g_WalkTicks = 0;
}

public Action Timer_Walk(Handle timer, any stages)
{
    int standIn = StandIn();
    g_WalkTicks++;
    if (standIn <= 0)
    {
        return EndWalk(stages);
    }
    if (g_WalkStep > 1 && (g_WalkWon || g_WalkLost || GetGameTime() - g_WalkBeganAt > float(WALK_WAVE_WAIT)))
    {
        PrintWalkEnd(g_WalkWon ? "won" : (g_WalkLost ? "lost" : "late"));
        SetEntityMoveType(standIn, MOVETYPE_WALK);
        SetEntProp(standIn, Prop_Data, "m_takedamage", 2);
        if ((!g_WalkWon && !g_WalkLost) || (g_WalkWon && ++g_WalkPlayed >= g_WalkGoal) || g_WalkTry > 3)
        {
            return EndWalk(stages);
        }
        NextWalkWave();
        return Plugin_Continue;
    }
    switch (g_WalkStep)
    {
        case 1:
        {
            if (g_WalkBegan)
            {
                int wave = WaveNow();
                g_WalkTry = wave == g_WalkWave ? g_WalkTry + 1 : 1;
                g_WalkWave = wave;
                SetWalkStep(2);
            }
            else if (g_WalkTicks >= WALK_READY_WAIT)
            {
                return EndWalk(stages);
            }
            else if (g_WalkTicks > 12 && g_WalkTicks % 5 == 1 && IsBetweenWaves())
            {
                // Not at once: a won wave's round restarts first.
                StandInAlive();
                FakeClientCommand(standIn, "tournament_player_readystate 1");
            }
        }
        case 2:
        {
            if (g_WalkTicks == WALK_LOOK - 1)
            {
                TF2_RespawnPlayer(standIn);
            }
            else if (g_WalkTicks >= WALK_LOOK)
            {
                PrintWalkWave(standIn);
                g_WalkDiedAt = GetGameTime();
                ForcePlayerSuicide(standIn);
                SetWalkStep(3);
            }
        }
        case 3:
        {
            if (!IsPlayerAlive(standIn) && g_WalkTicks < WALK_RESPAWN_WAIT)
            {
                return Plugin_Continue;
            }
            char map[PLATFORM_MAX_PATH];
            GetCurrentMap(map, sizeof(map));
            PrintToServer("[HOSTCHECK] WALKRESPAWN map=%s wave=%d seconds=%.0f", map, g_WalkWave, IsPlayerAlive(standIn) ? GetGameTime() - g_WalkDiedAt : -1.0);
            StandInAlive();
            SetWalkStep(g_WalkWave == 2 && g_WalkTry == 1 ? 5 : 4);
        }
        case 4:
        {
            if (!WalkTankTick(standIn))
            {
                WalkObjective(standIn);
            }
        }
        case 5:
        {
            // Again while the clock has more: a map adds time when a robot
            // takes a point (cp_badlands, cp_foundry).
            strcopy(g_WalkBy, sizeof(g_WalkBy), "expired");
            if (g_WalkTicks == 1 || AttackClockLeft() > float(WALK_LOSE))
            {
                ExpireAttackClock(WALK_LOSE);
            }
        }
    }
    return Plugin_Continue;
}

// ---- BLU's objective, as a player does it --------------------------------------------

void WalkObjective(int standIn)
{
    bool koth = GameRules_GetProp("m_bPlayingKoth") != 0;
    int area = !koth && g_WalkTicks < WALK_CAPTURE_WAIT ? FindWalkArea() : -1;
    if (area == -1)
    {
        strcopy(g_WalkBy, sizeof(g_WalkBy), "owner");
        SetEntityMoveType(standIn, MOVETYPE_WALK);
        AttackTick(standIn);
        return;
    }
    strcopy(g_WalkBy, sizeof(g_WalkBy), "capture");
    if (g_WalkTicks % 30 == 5)
    {
        PrintWalkCart(standIn, area);
    }
    if (!IsPlayerAlive(standIn))
    {
        TF2_RespawnPlayer(standIn);
        return;
    }
    float at[3];
    float mins[3];
    float maxs[3];
    float robot[3];
    float angles[3];
    float forwards[3];
    float right[3];
    float up[3];
    GetEntPropVector(area, Prop_Data, "m_vecAbsOrigin", at);
    GetEntPropVector(area, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(area, Prop_Send, "m_vecMaxs", maxs);
    // A cart's area turns with the cart, and its middle lies off its origin.
    GetEntPropVector(area, Prop_Data, "m_angAbsRotation", angles);
    GetAngleVectors(angles, forwards, right, up);
    for (int axis = 0; axis < 3; axis++)
    {
        at[axis] += forwards[axis] * (mins[0] + maxs[0]) / 2.0 - right[axis] * (mins[1] + maxs[1]) / 2.0 + up[axis] * (mins[2] + maxs[2]) / 2.0;
    }
    at[2] -= 36.0;
    // This is about the map, not about the fight: the robots cannot kill it. A
    // noclip player touches the area and never stands in the cart's way.
    SetEntProp(standIn, Prop_Data, "m_takedamage", 0);
    SetEntityMoveType(standIn, MOVETYPE_NOCLIP);
    TeleportEntity(standIn, at, NULL_VECTOR, view_as<float>({0.0, 0.0, 0.0}));
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client))
        {
            GetClientAbsOrigin(client, robot);
            if (GetVectorDistance(at, robot) < WALK_ROBOTS_OFF)
            {
                ForcePlayerSuicide(client);
            }
        }
    }
}

// The capture area BLU has to stand in now: of the first point in play that is
// still RED's, or the cart's.
int FindWalkArea()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    bool rounds = GetEntProp(resource, Prop_Send, "m_bPlayingMiniRounds") != 0;
    bool payload = FindWalkCart() != -1;
    int best = -1;
    int bestIndex = 99;
    int area = -1;
    char wanted[64];
    char name[64];
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
    {
        if (GetEntProp(area, Prop_Data, "m_bDisabled"))
        {
            continue;
        }
        if (payload && GetEntPropEnt(area, Prop_Data, "m_pParent") > MaxClients)
        {
            return area;
        }
        GetEntPropString(area, Prop_Data, "m_iszCapPointName", wanted, sizeof(wanted));
        int point = -1;
        while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
        {
            GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
            int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
            if (StrEqual(name, wanted, false) && index < bestIndex && GetEntProp(point, Prop_Send, "m_iTeamNum") != view_as<int>(TFTeam_Blue)
                && !GetEntProp(resource, Prop_Send, "m_bCPLocked", _, index) && (!rounds || GetEntProp(resource, Prop_Send, "m_bInMiniRound", _, index)))
            {
                best = area;
                bestIndex = index;
            }
        }
    }
    return best;
}

// Every half a minute on a payload map: how far the cart is and who pushes.
void PrintWalkCart(int standIn, int area)
{
    int watcher = FindWalkWatcher();
    int cart = FindWalkCart();
    if (watcher == -1 || cart == -1)
    {
        return;
    }
    float me[3];
    float at[3];
    GetClientAbsOrigin(standIn, me);
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", at);
    PrintToServer("[HOSTCHECK] WALKCART wave=%d seconds=%.0f progress=%.2f cappers=%d alive=%d speed=%.0f away=%.0f area=%d",
        g_WalkWave, GetGameTime() - g_WalkBeganAt, GetEntPropFloat(watcher, Prop_Send, "m_flTotalProgress"), GetEntProp(watcher, Prop_Send, "m_nNumCappers"),
        IsPlayerAlive(standIn), GetEntPropFloat(cart, Prop_Data, "m_flSpeed"), GetVectorDistance(me, at), area);
}

void PrintWalkEnd(const char[] end)
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[HOSTCHECK] WALKEND map=%s wave=%d try=%d end=%s by=%s seconds=%.0f added=%d",
        map, g_WalkWave, g_WalkTry, end, g_WalkBy, GetGameTime() - g_WalkBeganAt, g_WalkAdded);
    PrintWalkTank(map, g_WalkWave);
}

Action EndWalk(int stages)
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[HOSTCHECK] WALKDONE map=%s waves=%d of=%d stages=%d step=%d", map, g_WalkPlayed, g_WalkGoal, stages, g_WalkStep);
    g_WalkStep = 6;
    LeaveMap();
    return Plugin_Stop;
}
