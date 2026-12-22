// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of what hits a Tank on a payload map
// (github.com/AttackonTeufort/AOT/issues/98), bots only, on a test server
// (sv_lan 1). Run by tools/tank-hit-check.ts, which sets aot_popfile to a
// mission whose wave sends three Tanks one after the other (adv_wormhole_wreck
// wave 4) and writes data/aot_tank_points.txt: points on the outside of the
// Tank's own models, treads and bomb too, each with the side it is seen from.
//   1. a stand-in bot joins the humans' side and the wave is started;
//   2. each Tank has another size: the cart's (aot_tank_size 0), 0.35, 0.7. It
//      is stopped right after it spawned and then again and again on its way,
//      in turns and on slopes. Nothing hurts it until the test is done with it;
//   3. at a stop every point is shot at from its side: a bullet's trace, a
//      trace against the collision box, and a real projectile, another one at
//      each stop (rocket, Direct Hit rocket, the same x2.6, pipe, arrow). Then
//      rockets that land beside the Tank and rockets that fly past its edge:
//      where they went off and what they did. While it drives: a volley more;
//   4. the first Tank drives freely for a while: how smoothly the payload bar
//      follows it, and what AOT's timer for that costs;
//   5. one line per size, side and weapon, then
//   [TANKHIT] RESULT map=<map> ... pass=<0|1>, then quit.

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <tf2>
#include <tf2_stocks>
#include <profiler>
#include <aot>

#define JOIN_AFTER 10
#define JUMP_AFTER 15
#define GIVE_UP_AFTER 1500
#define TANK_COMES 90
#define TICK 0.1

#define SIZES 3
#define STOPS 6
// Seconds: from the spawn to the first stop, from the stop to the first shot
// (the box settles), from the last shot to the count, between two stops at
// most, of the free drive. A stop stays under the 8 s after which AOT moves a
// Tank on that makes no progress.
#define SPAWN_WAIT 1.0
#define SETTLE 0.3
#define FLY 1.2
#define DRIVE_LEAST 5.0
#define DRIVE_MOST 12.0
#define DRIVE_VOLLEY 2.5
#define FREE_DRIVE 25.0

enum
{
    PHASE_NONE,
    PHASE_SPAWN,
    PHASE_SETTLE,
    PHASE_FIRE,
    PHASE_FREE,
    PHASE_DRIVE,
    PHASE_DONE
}

bool g_Mission;
bool g_WaveOn;
bool g_Jumped;
int g_Wave;
int g_Ticks;
int g_WaitTicks;
int g_StandIn;
int g_TankRef = INVALID_ENT_REFERENCE;
// The Tank in play: 0 to SIZES - 1, -1 before the first.
int g_Size = -1;
int g_Phase;
float g_PhaseAt;
float g_LastShotAt;
int g_Stop;
int g_AllStops;
bool g_Volley;
bool g_Killing;
float g_Speed;
float g_StopAt[3];
float g_LastAt[3];
float g_Velocity[3];
// Yaw (within a quarter turn) and pitch of this Tank's stops.
float g_StopYaw[STOPS];
float g_StopPitch[STOPS];
float g_Tanks[SIZES];
int g_Lost;
// Players' boxes that the Tank did not stop.
int g_PlayersThrough;

public Plugin myinfo =
{
    name = "AOT Tank hit test",
    author = "AOT contributors",
    description = "Bots-only in-game test of what hits AOT's Tanks",
    version = "1",
    url = "https://github.com/AttackonTeufort/AOT"
};

#include "aot_tank_hit_test/setup.inc"
#include "aot_tank_hit_test/model.inc"
#include "aot_tank_hit_test/shots.inc"
#include "aot_tank_hit_test/count.inc"
#include "aot_tank_hit_test/bar.inc"

public void OnPluginStart()
{
    HookEvent("mvm_begin_wave", Event_Wave, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", Event_WaveFailed, EventHookMode_PostNoCopy);
    InitShots();
}

public void OnMapStart()
{
    g_Mission = false;
    g_WaveOn = false;
    g_Jumped = false;
    g_Ticks = 0;
    g_WaitTicks = 0;
    g_StandIn = 0;
    g_Size = -1;
    g_Phase = PHASE_NONE;
    g_Wave = GetCommandLineParamInt("-aot_tank_hit_wave", 4);
    if (!ReadPoints())
    {
        Finish("no points");
        return;
    }
    CreateTimer(1.0, Timer_Second, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
    CreateTimer(TICK, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    PrintToServer("[TANKHIT] mission loaded map=%s mission=%s wave=%d", map, popfile, g_Wave);
    ServerCommand("tf_mvm_min_players_to_start 1");
}

public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "aot_tank_size") || StrEqual(kind, "aot_tank_unstick") || StrEqual(kind, "aot_tank_offtrack") || StrEqual(kind, "aot_tank_deploying"))
    {
        PrintToServer("[TANKHIT] %s %s", kind, detail);
    }
}

public void Event_Wave(Event event, const char[] name, bool dontBroadcast)
{
    if (g_WaveOn)
    {
        return;
    }
    int wave = Wave();
    PrintToServer("[TANKHIT] wave %d began t=%d", wave, g_Ticks);
    if (wave == g_Wave)
    {
        g_WaveOn = true;
        SetNextSize(0);
        return;
    }
    // The ready came first: the wave starts over at the one wanted.
    g_Jumped = false;
    g_WaitTicks = JUMP_AFTER - 3;
}

public void Event_WaveFailed(Event event, const char[] name, bool dontBroadcast)
{
    // TF2 sends it on a wave jump too.
    if (g_WaveOn)
    {
        g_Lost++;
        PrintToServer("[TANKHIT] wave lost t=%d", g_Ticks);
    }
}

void SetNextSize(int size)
{
    static const char sizes[SIZES][] = { "0", "0.35", "0.7" };
    ServerCommand("aot_tank_size %s", sizes[size]);
    ServerExecute();
    g_WaitTicks = 0;
}

public Action Timer_Second(Handle timer)
{
    if (g_Phase == PHASE_DONE)
    {
        return Plugin_Stop;
    }
    g_Ticks++;
    g_WaitTicks++;
    if (g_Ticks >= GIVE_UP_AFTER)
    {
        return Finish("out of time");
    }
    if (!g_Mission || g_Ticks < JOIN_AFTER)
    {
        return Plugin_Continue;
    }
    int standIn = StandIn();
    if (!g_WaveOn)
    {
        if (g_WaitTicks >= JUMP_AFTER && !g_Jumped && standIn > 0)
        {
            g_Jumped = true;
            JumpToWave();
        }
        else if (g_Jumped && g_WaitTicks > JUMP_AFTER + 3)
        {
            Ready(standIn);
        }
        return g_WaitTicks >= 240 ? Finish("no wave began") : Plugin_Continue;
    }
    if (g_Lost > 0)
    {
        return Finish("the wave was lost");
    }
    KillRobots(standIn);
    if (g_Phase == PHASE_NONE && g_WaitTicks >= TANK_COMES)
    {
        return Finish("no Tank came");
    }
    return Plugin_Continue;
}

void SetPhase(int phase)
{
    g_Phase = phase;
    g_PhaseAt = GetGameTime();
}

// Ten times a second: the Tank's stops, shots and drives.
public Action Timer_Tick(Handle timer)
{
    if (g_Phase == PHASE_DONE)
    {
        return Plugin_Stop;
    }
    int standIn = GetClientOfUserId(g_StandIn);
    if (!g_WaveOn || standIn <= 0)
    {
        return Plugin_Continue;
    }
    int tank = CurrentTank();
    if (tank == -1)
    {
        if (g_Phase != PHASE_NONE)
        {
            PrintToServer("[TANKHIT] Tank %d is gone in phase %d", g_Size + 1, g_Phase);
            return NextTank();
        }
        return Plugin_Continue;
    }
    float now = GetGameTime();
    float passed = now - g_PhaseAt;
    float origin[3];
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", origin);
    SubtractVectors(origin, g_LastAt, g_Velocity);
    ScaleVector(g_Velocity, 1.0 / TICK);
    g_LastAt = origin;
    switch (g_Phase)
    {
        case PHASE_NONE:
        {
            g_Size++;
            g_Stop = 0;
            SDKHook(tank, SDKHook_OnTakeDamage, OnTankDamage);
            SetPhase(PHASE_SPAWN);
        }
        case PHASE_SPAWN:
        {
            if (passed >= SPAWN_WAIT)
            {
                g_Tanks[g_Size] = GetEntPropFloat(tank, Prop_Send, "m_flModelScale");
                StopTank(tank);
                CheckBones(tank);
            }
        }
        case PHASE_SETTLE:
        {
            if (passed >= SETTLE)
            {
                PrintStop(tank);
                PlayersAt(tank);
                TraceAll(tank);
                PlanStop();
                g_LastShotAt = now;
                SetPhase(PHASE_FIRE);
            }
        }
        case PHASE_FIRE:
        {
            if (FireNext(tank, standIn))
            {
                g_LastShotAt = now;
            }
            else if (now - g_LastShotAt >= FLY)
            {
                CountShots();
                float moved = GetVectorDistance(origin, g_StopAt);
                if (moved > 1.0)
                {
                    PrintToServer("[TANKHIT] the Tank moved %.0f units in the stop", moved);
                }
                return EndStop(standIn, tank);
            }
        }
        case PHASE_FREE:
        {
            LookAtBar(tank);
            if (passed >= FREE_DRIVE)
            {
                EndBar();
                TimeBarTimer();
                SetPhase(PHASE_DRIVE);
                g_Volley = false;
            }
        }
        case PHASE_DRIVE:
        {
            if (!g_Volley && passed >= DRIVE_VOLLEY)
            {
                g_Volley = true;
                PlanVolley();
            }
            FireNext(tank, standIn);
            if (passed >= DRIVE_LEAST && (passed >= DRIVE_MOST || IsNewPose(tank)))
            {
                CountShots();
                StopTank(tank);
            }
        }
    }
    return Plugin_Continue;
}

void StopTank(int tank)
{
    if (g_Speed <= 0.0)
    {
        g_Speed = HasEntProp(tank, Prop_Data, "m_speed") ? GetEntPropFloat(tank, Prop_Data, "m_speed") : 75.0;
    }
    SetTankSpeed(tank, 0.0);
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", g_StopAt);
    SetPhase(PHASE_SETTLE);
}

void SetTankSpeed(int tank, float speed)
{
    SetVariantFloat(speed);
    AcceptEntityInput(tank, "SetSpeed");
}

Action EndStop(int standIn, int tank)
{
    g_Stop++;
    g_AllStops++;
    if (g_Stop >= STOPS)
    {
        SetTankSpeed(tank, g_Speed);
        g_Killing = true;
        KillTank(standIn, tank);
        g_Killing = false;
        return NextTank();
    }
    SetTankSpeed(tank, g_Speed);
    g_Volley = false;
    SetPhase(g_Size == 0 && g_Stop == 1 ? PHASE_FREE : PHASE_DRIVE);
    return Plugin_Continue;
}

Action NextTank()
{
    CountShots();
    g_Speed = 0.0;
    g_TankRef = INVALID_ENT_REFERENCE;
    if (g_Size + 1 >= SIZES)
    {
        return Finish("");
    }
    SetNextSize(g_Size + 1);
    SetPhase(PHASE_NONE);
    return Plugin_Continue;
}

// Within a quarter turn: the box is the same at 0 and 90 degrees.
float QuarterYaw(float yaw)
{
    while (yaw < 0.0)
    {
        yaw += 90.0;
    }
    while (yaw >= 90.0)
    {
        yaw -= 90.0;
    }
    return yaw;
}

// Whether the Tank stands turned or tilted as at none of its stops yet.
bool IsNewPose(int tank)
{
    float angles[3];
    GetEntPropVector(tank, Prop_Data, "m_angAbsRotation", angles);
    float yaw = QuarterYaw(angles[1]);
    float pitch = AngleOf(angles[0]);
    for (int stop = 0; stop < g_Stop; stop++)
    {
        float turned = FloatAbs(yaw - g_StopYaw[stop]);
        turned = turned > 45.0 ? 90.0 - turned : turned;
        if (turned < 15.0 && FloatAbs(pitch - g_StopPitch[stop]) < 5.0)
        {
            return false;
        }
    }
    return true;
}

float AngleOf(float angle)
{
    return angle > 180.0 ? angle - 360.0 : angle;
}

void PrintStop(int tank)
{
    float angles[3];
    float mins[3];
    float maxs[3];
    GetEntPropVector(tank, Prop_Data, "m_angAbsRotation", angles);
    GetEntPropVector(tank, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(tank, Prop_Send, "m_vecMaxs", maxs);
    g_StopYaw[g_Stop] = QuarterYaw(angles[1]);
    g_StopPitch[g_Stop] = AngleOf(angles[0]);
    float seenMins[3];
    float seenMaxs[3];
    SeenBox(tank, seenMins, seenMaxs);
    PrintToServer("[TANKHIT] STOP size=%.2f stop=%d yaw=%.0f pitch=%.0f roll=%.0f solid=%d box=(%.0f %.0f %.0f)(%.0f %.0f %.0f) seen=(%.0f %.0f %.0f)(%.0f %.0f %.0f)",
        g_Tanks[g_Size], g_Stop + 1, AngleOf(angles[1]), AngleOf(angles[0]), AngleOf(angles[2]), GetEntProp(tank, Prop_Send, "m_nSolidType"),
        mins[0], mins[1], mins[2], maxs[0], maxs[1], maxs[2], seenMins[0], seenMins[1], seenMins[2], seenMaxs[0], seenMaxs[1], seenMaxs[2]);
}

// A standing player's box, sent at the Tank from all around it and put in its
// middle: the Tank has to stop the first ones and to hold the last one. The gap
// is from its middle to the player's.
void PlayersAt(int tank)
{
    static const float mins[3] = { -24.0, -24.0, 0.0 };
    static const float maxs[3] = { 24.0, 24.0, 82.0 };
    float middle[3];
    float angles[3];
    float from[3];
    float end[3];
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", middle);
    GetEntPropVector(tank, Prop_Data, "m_angAbsRotation", angles);
    middle[2] += 8.0;
    char gaps[96];
    int through;
    for (int way = 0; way < 8; way++)
    {
        float turn = DegToRad(angles[1] + 45.0 * way);
        from = middle;
        from[0] += Cosine(turn) * 250.0;
        from[1] += Sine(turn) * 250.0;
        TR_ClipRayHullToEntity(from, middle, mins, maxs, MASK_PLAYERSOLID, tank);
        TR_GetEndPosition(end);
        bool hit = TR_DidHit() && !TR_StartSolid();
        through += hit ? 0 : 1;
        Format(gaps, sizeof(gaps), "%s %.0f", gaps, hit ? GetVectorDistance(end, middle) : -1.0);
    }
    TR_ClipRayHullToEntity(middle, middle, mins, maxs, MASK_PLAYERSOLID, tank);
    bool inside = TR_StartSolid() || TR_DidHit();
    through += inside ? 0 : 1;
    g_PlayersThrough += through;
    PrintToServer("[TANKHIT] PLAYERS size=%.2f stop=%d through=%d inside=%d gaps=%s", g_Tanks[g_Size], g_Stop + 1, through, inside, gaps);
}

Action Finish(const char[] stopped)
{
    if (g_Phase == PHASE_DONE)
    {
        return Plugin_Stop;
    }
    g_Phase = PHASE_DONE;
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    int missed = PrintShots();
    PrintToServer("[TANKHIT] RESULT map=%s tanks=%d stops=%d missed=%d players_through=%d stopped=\"%s\" pass=%d",
        map, g_Size + 1, g_AllStops, missed, g_PlayersThrough, stopped, missed == 0 && g_PlayersThrough == 0 && stopped[0] == '\0' ? 1 : 0);
    CreateTimer(3.0, Timer_Quit);
    return Plugin_Stop;
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
