// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_ENDS_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_ENDS_INCLUDED

// The AOT host check: the two other ways a wave ends for BLU's attacking
// humans (AOT's blu_attack.inc), after the upgrade check loaded the mission
// again (money.inc). Only on a server started with -aot_host_check_ends
// (host-check.ts does that when AOT_CHECK_ENDS is set): it takes minutes.
//  1. The clock: BLU's time in wave 1 is ENDS_CLOCK seconds and nobody
//     attacks. The map's own round timer is set to it just after the wave
//     began; on a map without one it is aot_attack_time, and on a hill RED
//     holds it (walk.inc, ExpireAttackClock). The wave must be lost once and
//     come back as wave 1.
//  2. The last wave: the stand-in jumps to it as an admin would
//     (tf_mvm_jump_to_wave) and completes BLU's objective. AOT must report
//     the wave and the mission as won, once each.
//   [HOSTCHECK] ENDS map=<map> clock_set=<s> clock_ran=<s from the wave's
//               start to the lost round; -1 never> clock_failed=<lost waves
//               the players are told of> clock_won=<waves won> clock_wave=<before>/<after>
//               last=<the last wave> last_lost=<the same>
//               last_won=<mvm_wave_complete events> mission=<mvm_mission_complete
//               events> next=<AOT's next wave: 0> did=<what the stand-in did>
//               ok=<0|1>
// Then the mission is loaded once more and played wave after wave (walk.inc).
// Included from money.inc.

#include "walk.inc"

#define ENDS_CLOCK 20
// The map's timer runs this long after the wave began (AOT's attack_timer.inc).
#define ENDS_CLOCK_AFTER 5
#define ENDS_WAIT 120
#define ENDS_OBJECTIVE 300

// 0 not run, 1 wait for wave 1, 2 the clock runs, 3 wait for the restart,
// 4 wait for the last wave, 5 its objective, 6 after it, 7 done.
int g_EndsStep;
int g_EndsTicks;
int g_EndsClock;
float g_EndsBegan;
float g_EndsRan;
int g_EndsWave[2];
int g_EndsLast;
int g_EndsCount[4];
int g_EndsFirst[2];

void ResetEnds()
{
    static bool hooked = false;
    if (!hooked)
    {
        hooked = true;
        HookEvent("mvm_begin_wave", Event_EndsBegin, EventHookMode_PostNoCopy);
        HookEvent("mvm_wave_failed", Event_EndsFailed);
        HookEvent("teamplay_round_win", Event_EndsRoundWin, EventHookMode_PostNoCopy);
        HookEvent("mvm_wave_complete", Event_EndsWon, EventHookMode_PostNoCopy);
        HookEvent("mvm_mission_complete", Event_EndsMission, EventHookMode_PostNoCopy);
    }
    g_EndsStep = 0;
    ResetWalk();
}

public void Event_EndsBegin(Event event, const char[] name, bool dontBroadcast)
{
    g_EndsCount[0]++;
    g_EndsBegan = GetGameTime();
}

public void Event_EndsFailed(Event event, const char[] name, bool dontBroadcast)
{
    // TF2 fires it for every reset of the mission, also the one after the last
    // wave's win; a lost wave is one the players are told of.
    if (!dontBroadcast)
    {
        g_EndsCount[1]++;
    }
}

// The lost round: mvm_wave_failed follows when TF2 restarts it.
public void Event_EndsRoundWin(Event event, const char[] name, bool dontBroadcast)
{
    if (g_EndsStep == 2 && g_EndsRan < 0.0)
    {
        g_EndsRan = GetGameTime() - g_EndsBegan;
    }
}

public void Event_EndsWon(Event event, const char[] name, bool dontBroadcast)
{
    g_EndsCount[2]++;
}

public void Event_EndsMission(Event event, const char[] name, bool dontBroadcast)
{
    g_EndsCount[3]++;
}

void NextEndsStep(int step)
{
    g_EndsStep = step;
    g_EndsTicks = 0;
}

void ClearEndsCounts()
{
    for (int i = 0; i < sizeof(g_EndsCount); i++)
    {
        g_EndsCount[i] = 0;
    }
}

// From EndUpgrades: true while this runs; it calls LeaveMap when done.
bool StartEnds()
{
    ConVar clock = FindConVar("aot_attack_time");
    if (g_EndsStep != 0 || clock == null || !IsAttackMode() || !FindCommandLineParam("-aot_host_check_ends"))
    {
        return false;
    }
    g_EndsClock = clock.IntValue;
    clock.IntValue = ENDS_CLOCK;
    g_EndsRan = -1.0;
    g_EndsWave[0] = WaveNow();
    g_EndsWave[1] = -1;
    g_EndsLast = -1;
    ClearEndsCounts();
    ResetAttack();
    NextEndsStep(1);
    CreateTimer(1.0, Timer_Ends, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
    return true;
}

public Action Timer_Ends(Handle timer)
{
    int standIn = StandIn();
    g_EndsTicks++;
    bool late = g_EndsTicks >= (g_EndsStep == 5 ? ENDS_OBJECTIVE : ENDS_WAIT);
    if (standIn <= 0 || (late && g_EndsStep < 6 && g_EndsStep != 3))
    {
        return EndEnds();
    }
    if ((g_EndsStep == 1 || g_EndsStep == 4) && g_EndsCount[0] == 0)
    {
        if (g_EndsTicks % 5 == 1 && IsBetweenWaves())
        {
            StandInAlive();
            FakeClientCommand(standIn, "tournament_player_readystate 1");
        }
        return Plugin_Continue;
    }
    switch (g_EndsStep)
    {
        case 1, 4:
        {
            NextEndsStep(g_EndsStep + 1);
        }
        case 2:
        {
            if (g_EndsCount[1] > 0)
            {
                NextEndsStep(3);
            }
            else if (g_EndsTicks == ENDS_CLOCK_AFTER)
            {
                ExpireAttackClock(RoundToNearest(float(ENDS_CLOCK) - (GetGameTime() - g_EndsBegan)));
            }
        }
        case 3:
        {
            // TF2 brings the wave back some seconds after the lost round.
            if (!late && (g_EndsTicks < 12 || !IsBetweenWaves()))
            {
                return Plugin_Continue;
            }
            g_EndsWave[1] = WaveNow();
            g_EndsFirst[0] = g_EndsCount[1];
            g_EndsFirst[1] = g_EndsCount[2];
            FindConVar("aot_attack_time").IntValue = g_EndsClock;
            int resource = FindEntityByClassname(-1, "tf_objective_resource");
            g_EndsLast = GetEntProp(resource, Prop_Send, "m_nMannVsMachineMaxWaveCount");
            int flags = GetCommandFlags("tf_mvm_jump_to_wave");
            SetCommandFlags("tf_mvm_jump_to_wave", flags & ~FCVAR_CHEAT);
            ServerCommand("tf_mvm_jump_to_wave %d", g_EndsLast);
            ServerExecute();
            SetCommandFlags("tf_mvm_jump_to_wave", flags);
            ClearEndsCounts();
            NextEndsStep(4);
        }
        case 5:
        {
            if (g_EndsCount[1] > 0 || g_EndsCount[3] > 0)
            {
                NextEndsStep(6);
                return Plugin_Continue;
            }
            AttackTick(standIn);
        }
        case 6:
        {
            // Some seconds for a second event, or a lost round after the win.
            if (g_EndsTicks >= 8)
            {
                return EndEnds();
            }
        }
    }
    return Plugin_Continue;
}

Action EndEnds()
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    if (g_EndsLast == -1)
    {
        g_EndsFirst[0] = g_EndsCount[1];
        g_EndsFirst[1] = g_EndsCount[2];
        ClearEndsCounts();
    }
    bool ok = g_EndsFirst[0] == 1 && g_EndsFirst[1] == 0 && g_EndsWave[0] == g_EndsWave[1] && FloatAbs(g_EndsRan - float(ENDS_CLOCK)) < 3.0
        && g_EndsCount[1] == 0 && g_EndsCount[2] == 1 && g_EndsCount[3] == 1 && g_AttackNext == 0;
    PrintToServer("[HOSTCHECK] ENDS map=%s clock_set=%d clock_ran=%.1f clock_failed=%d clock_won=%d clock_wave=%d/%d last=%d last_lost=%d last_won=%d mission=%d next=%d did=%s ok=%d",
        map, ENDS_CLOCK, g_EndsRan, g_EndsFirst[0], g_EndsFirst[1], g_EndsWave[0], g_EndsWave[1], g_EndsLast,
        g_EndsCount[1], g_EndsCount[2], g_EndsCount[3], g_AttackNext, g_AttackDid, ok);
    FindConVar("aot_attack_time").IntValue = g_EndsClock;
    g_EndsStep = 7;
    AOT_LoadMission(g_UpgradeMission);
    CreateTimer(MONEY_LOAD_WAIT, Timer_EndsLeave, _, TIMER_FLAG_NO_MAPCHANGE);
    return Plugin_Stop;
}

public Action Timer_EndsLeave(Handle timer)
{
    if (!StartWalk())
    {
        LeaveMap();
    }
    return Plugin_Stop;
}
