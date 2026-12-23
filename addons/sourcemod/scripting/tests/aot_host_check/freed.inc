// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_FREED_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_FREED_INCLUDED

// The AOT host check: with the humans on BLU, BLU's gates are shut before
// every wave (aot/blu_gates.inc, #104) and every BLU human can move once it
// begins (aot/blu_free.inc, #106). Read from AOT's traces: its count of the
// gate doors before wave 1, after a won wave and after a lost one, and of the
// humans that can move. And as wave 2 begins the stand-in is frozen the way
// TF2 does it (FL_FROZEN): AOT must let it go within FREED_WAIT seconds.
//   [HOSTCHECK] FREED map=<map> attack=<0|1> first=<shut>/<gate doors>
//               won=<shut>/<gate doors> waiting=<gates with a player in the way>
//               lost=<shut>/<gate doors> let=<1|0|-1 not tried>
//               moving=<can move>/<living, over every wave that began>
//               opened=<fewest that opened>/<gate doors shut as a wave began>
// A wave that is over before the look tries the frozen human again in the next.
// -1/-1: that moment did not come. Included from won.inc.

#define FREED_WAIT 2.5

bool g_FreedHooked;
int g_FreedFirst[2];
int g_FreedWon[2];
int g_FreedLost[2];
int g_FreedWaiting;
int g_FreedLet;
int g_FreedMoving;
int g_FreedLiving;
int g_FreedOpened[2];

void ResetFreed()
{
    if (!g_FreedHooked)
    {
        g_FreedHooked = true;
        HookEvent("mvm_begin_wave", Event_FreedBegin, EventHookMode_PostNoCopy);
    }
    for (int part = 0; part < 2; part++)
    {
        g_FreedFirst[part] = -1;
        g_FreedWon[part] = -1;
        g_FreedLost[part] = -1;
        g_FreedOpened[part] = -1;
    }
    g_FreedWaiting = 0;
    g_FreedLet = -1;
    g_FreedMoving = 0;
    g_FreedLiving = 0;
}

int ReadFreedNumber(const char[] detail, const char[] key)
{
    int at = StrContains(detail, key);
    return at != -1 ? StringToInt(detail[at + strlen(key)]) : 0;
}

void FreedSawTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "aot_blu_free"))
    {
        g_FreedMoving += ReadFreedNumber(detail, "free=");
        g_FreedLiving += ReadFreedNumber(detail, "living=");
        return;
    }
    if (StrEqual(kind, "aot_blu_gates_open"))
    {
        int opened = ReadFreedNumber(detail, "opened=");
        if (g_FreedOpened[0] == -1 || opened < g_FreedOpened[0])
        {
            g_FreedOpened[0] = opened;
            g_FreedOpened[1] = ReadFreedNumber(detail, "gates=");
        }
        return;
    }
    if (!StrEqual(kind, "aot_blu_gates") || StrContains(detail, "when=") != 0)
    {
        return;
    }
    int shut = ReadFreedNumber(detail, "shut=");
    int gates = ReadFreedNumber(detail, "gates=");
    if (StrContains(detail, "when=won") == 0)
    {
        g_FreedWon[0] = shut;
        g_FreedWon[1] = gates;
        g_FreedWaiting = ReadFreedNumber(detail, "waiting=");
    }
    else if (g_WaveWon)
    {
        g_FreedLost[0] = shut;
        g_FreedLost[1] = gates;
    }
    else
    {
        g_FreedFirst[0] = shut;
        g_FreedFirst[1] = gates;
    }
}

public void Event_FreedBegin(Event event, const char[] name, bool dontBroadcast)
{
    int standIn = StandIn();
    if (!g_WaveWon || g_FreedLet != -1 || HumanSide() != view_as<int>(TFTeam_Blue) || standIn <= 0 || !IsPlayerAlive(standIn))
    {
        return;
    }
    g_FreedLet = 0;
    SetEntityFlags(standIn, GetEntityFlags(standIn) | FL_FROZEN);
    CreateTimer(FREED_WAIT, Timer_FreedLook, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_FreedLook(Handle timer)
{
    int standIn = StandIn();
    if (standIn > 0)
    {
        int resource = FindEntityByClassname(-1, "tf_objective_resource");
        bool running = GameRules_GetRoundState() == RoundState_RoundRunning && resource != -1 && GetEntProp(resource, Prop_Send, "m_bMannVsMachineBetweenWaves") == 0;
        g_FreedLet = (GetEntityFlags(standIn) & FL_FROZEN) == 0 ? 1 : (running ? 0 : -1);
        SetEntityFlags(standIn, GetEntityFlags(standIn) & ~FL_FROZEN);
    }
    return Plugin_Stop;
}

void PrintFreed(const char[] map)
{
    PrintToServer("[HOSTCHECK] FREED map=%s attack=%d first=%d/%d won=%d/%d waiting=%d lost=%d/%d let=%d moving=%d/%d opened=%d/%d", map, IsAttackMode(), g_FreedFirst[0], g_FreedFirst[1],
        g_FreedWon[0], g_FreedWon[1], g_FreedWaiting, g_FreedLost[0], g_FreedLost[1], g_FreedLet, g_FreedMoving, g_FreedLiving, g_FreedOpened[0], g_FreedOpened[1]);
}
