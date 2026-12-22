// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of the payload cart after the last Tank is gone
// (github.com/AttackonTeufort/AOT/issues/99), bots only, on a test server
// (sv_lan 1). Run by tools/tank-cart-check.ts, which sets aot_popfile to a
// mission whose wave sends three Tanks one after the other (adv_wormhole_wreck
// wave 4). The stock cart is measured first. Then, for each Tank, a stand-in
// is put inside the cart in the moment it is shown again and the cart is
// measured before anybody pushes it: how it faces, whether shots and players
// hit it, whether the stand-in is stuck, the payload bar.
//   A push     a robot pushes it: it moves on, and TF2's own facing is the
//              one it was shown with;
//   B soon     killed just before a checkpoint, and the map's time until the
//              cart rolls back set to 5 seconds: it rolls back by then;
//   C own      after a checkpoint was taken, the map's own time: it rolls
//              back then, and stops at that checkpoint;
//   D restart  the wave starts over while a Tank is out.
//   [TANKCART] RESULT map=<map> ... pass=<0|1>, then quit.

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <tf2>
#include <tf2_stocks>
#include <aot>

#define JOIN_AFTER 10
#define JUMP_AFTER 15
#define GIVE_UP_AFTER 1400
#define TANK_COMES 100
#define TICK 0.1
#define WAVE 4

#define CASE_PUSH 0
#define CASE_SOON 1
#define CASE_OWN 2
#define CASE_RESTART 3

// Seconds of a Tank's drive: least, most, and after it took a checkpoint. In
// the restart case: until the wave starts over.
#define DRIVE_LEAST 20.0
#define DRIVE_MOST 150.0
#define DRIVE_ON 4.0
// A Tank that starts this far along the track (B's checkpoint was the last
// one) dies soon, before it is at the end.
#define DRIVE_NEAR_END 0.95
#define DRIVE_SHORT 3.0
#define DRIVE_RESTART 8.0
#define SOON 5
// Seconds from the cart's return to the push, and until TF2 is told of a
// pusher when the robot at the cart did not count as one.
#define PUSH_AFTER 1.5
#define PUSH_TELL 5.0
#define ROLL_MOST 220.0

enum
{
    PHASE_WAIT,
    PHASE_TANK,
    PHASE_DRIVE,
    PHASE_DOWN,
    PHASE_SHOWN,
    PHASE_RESTARTED,
    PHASE_DONE
}

bool g_Mission;
int g_Ticks;
int g_WaitTicks;
int g_Jumps;
int g_StandIn;
int g_TankRef = INVALID_ENT_REFERENCE;
int g_Phase;
float g_PhaseAt;
int g_Case;
// From AOT's traces: the cart is just before the checkpoint it may not pass,
// and when a Tank last took one.
bool g_NearPoint;
float g_TookAt;
int g_RecedeTime = -1;
char g_Failed[256];

public Plugin myinfo =
{
    name = "AOT Tank cart test",
    author = "AOT contributors",
    description = "Bots-only in-game test of the payload cart after the last Tank",
    version = "1",
    url = "https://github.com/AttackonTeufort/AOT"
};

#include "aot_tank_cart_test/setup.inc"
#include "aot_tank_cart_test/measure.inc"
#include "aot_tank_cart_test/shown.inc"

public void OnMapStart()
{
    g_Mission = false;
    g_Ticks = 0;
    g_WaitTicks = 0;
    g_Jumps = 0;
    g_StandIn = 0;
    g_Case = CASE_PUSH;
    g_Failed[0] = '\0';
    SetPhase(PHASE_WAIT);
    CreateTimer(1.0, Timer_Second, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
    CreateTimer(TICK, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    PrintToServer("[TANKCART] mission loaded map=%s mission=%s", map, popfile);
    ServerCommand("tf_mvm_min_players_to_start 1");
}

public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    if (strncmp(kind, "aot_tank_cart", 13) != 0 && !StrEqual(kind, "aot_tank_point"))
    {
        return;
    }
    if (StrEqual(kind, "aot_tank_cart_follow"))
    {
        g_NearPoint = Field(detail, "limit") > 0 && Field(detail, "segment") + 1 >= Field(detail, "limit");
        return;
    }
    PrintToServer("[TANKCART] %s %s", kind, detail);
    if (StrEqual(kind, "aot_tank_point"))
    {
        g_TookAt = GetGameTime();
    }
    else if (StrEqual(kind, "aot_tank_cart") && StrContains(detail, "restored=") == 0 && g_Phase == PHASE_DOWN)
    {
        // Shown again in this moment: the stand-in is inside it.
        CartShown();
    }
}

void SetPhase(int phase)
{
    g_Phase = phase;
    g_PhaseAt = GetGameTime();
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
    KeepRobots(standIn);
    if (g_Phase == PHASE_WAIT && g_WaitTicks >= JUMP_AFTER && standIn > 0)
    {
        if (!MeasureStock())
        {
            return Finish("no cart");
        }
        JumpToWave();
        SetPhase(PHASE_TANK);
    }
    else if (g_Phase == PHASE_TANK)
    {
        if (g_WaitTicks > 3)
        {
            Ready(standIn);
        }
        if (g_WaitTicks >= TANK_COMES)
        {
            if (++g_Jumps > 2)
            {
                return Finish("no Tank came");
            }
            JumpToWave();
            SetPhase(PHASE_TANK);
        }
    }
    return Plugin_Continue;
}

public Action Timer_Tick(Handle timer)
{
    if (g_Phase == PHASE_DONE)
    {
        return Plugin_Stop;
    }
    float passed = GetGameTime() - g_PhaseAt;
    int tank = CurrentTank();
    switch (g_Phase)
    {
        case PHASE_TANK:
        {
            if (tank != -1)
            {
                TankCame(tank);
            }
        }
        case PHASE_DRIVE:
        {
            if (tank == -1)
            {
                return Finish("the Tank was gone too early");
            }
            return Drive(tank, passed);
        }
        case PHASE_DOWN:
        {
            if (passed >= 10.0)
            {
                return Finish("the cart was not shown");
            }
        }
        case PHASE_SHOWN:
        {
            return WatchCart(tank, passed);
        }
        case PHASE_RESTARTED:
        {
            if (passed >= 6.0)
            {
                Measure("D restart", false);
                return Finish("");
            }
        }
    }
    return Plugin_Continue;
}

void TankCame(int tank)
{
    PrintToServer("[TANKCART] Tank of case %d came t=%d", g_Case, g_Ticks);
    SetVariantFloat(150.0);
    AcceptEntityInput(tank, "SetSpeed");
    g_NearPoint = false;
    g_TookAt = 0.0;
    SetPhase(PHASE_DRIVE);
}

Action Drive(int tank, float passed)
{
    bool enough = passed >= DRIVE_LEAST;
    switch (g_Case)
    {
        case CASE_SOON:
        {
            enough = enough && g_NearPoint;
        }
        case CASE_OWN:
        {
            enough = (g_TookAt > 0.0 && GetGameTime() - g_TookAt >= DRIVE_ON) || (passed >= DRIVE_SHORT && Progress() >= DRIVE_NEAR_END);
        }
        case CASE_RESTART:
        {
            if (passed >= DRIVE_RESTART)
            {
                JumpToWave();
                SetPhase(PHASE_RESTARTED);
            }
            return Plugin_Continue;
        }
    }
    if (!enough && passed < DRIVE_MOST)
    {
        return Plugin_Continue;
    }
    PrintToServer("[TANKCART] the Tank of case %d dies after %.0f s: near_point=%d took_point=%d", g_Case, passed, g_NearPoint, g_TookAt > 0.0);
    int watcher = RobotWatcher();
    if (watcher != -1 && HasEntProp(watcher, Prop_Data, "m_nTrainRecedeTime"))
    {
        if (g_RecedeTime == -1)
        {
            g_RecedeTime = GetEntProp(watcher, Prop_Data, "m_nTrainRecedeTime");
        }
        SetEntProp(watcher, Prop_Data, "m_nTrainRecedeTime", g_Case == CASE_SOON ? SOON : g_RecedeTime);
    }
    SetPhase(PHASE_DOWN);
    KillTank(GetClientOfUserId(g_StandIn), tank);
    return Plugin_Continue;
}

void Fail(const char[] what)
{
    static const char cases[][] = { "A", "B", "C", "D" };
    Format(g_Failed, sizeof(g_Failed), "%s%s%s:%s", g_Failed, g_Failed[0] == '\0' ? "" : ",", cases[g_Case], what);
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
    PrintToServer("[TANKCART] RESULT map=%s case=%d recede_time=%d stopped=\"%s\" failed=%s pass=%d",
        map, g_Case, g_RecedeTime, stopped, g_Failed[0] == '\0' ? "none" : g_Failed, stopped[0] == '\0' && g_Failed[0] == '\0' ? 1 : 0);
    CreateTimer(3.0, Timer_Quit);
    return Plugin_Stop;
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
