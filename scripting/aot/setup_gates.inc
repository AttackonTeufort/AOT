// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_SETUP_GATES_INCLUDED
    #endinput
#endif
#define _AOT_SETUP_GATES_INCLUDED

// AOT: a normal map's setup gates open once a wave runs.
// An attack/defend map keeps the attackers behind gates until the setup time
// of its round timer is over; the timer's OnSetupFinished output opens them
// (Dustbowl's start_timer triggers relay_stage1_gates, Gravel Pit's timer
// opens blue_spawn_start_door). In Mann vs. Machine the game keeps such a
// timer disabled and paused in its setup state, so the setup never ends and
// the robots, who spawn where the attackers do, stand behind closed gates for
// the whole wave. The host check saw it on Dustbowl, Gravel Pit and Egypt,
// with the humans on either side.
// The time between waves is the humans' setup, so once a wave runs AOT fires
// the output itself, once for each such timer: the map opens its own gates,
// as after a normal setup. Asteroid opens its gates in the last second of the
// setup instead (On1SecRemain), so a robot destruction map gets that output
// too. A timer that counts its setup down is left to do
// it. A round restart (a lost wave, payload_reset.inc) makes the timers again,
// and a new timer gets its output at the next wave. mvm_ maps keep their
// rules (AreAotMapRulesWanted).
// TF2 marks the nav areas behind a closed door as blocked and looks at the
// doors again when the setup ends (its event teamplay_setup_finished, or a
// point that is captured or unlocked). An output fired by AOT sends no event,
// so the robots stood in front of the open gates for the whole wave. AOT sends
// TF2's event too (nav_refresh.inc).
// Called once a second from map_rules.inc. Included from aot.sp.

// RT_STATE_SETUP in the SDK's shareddefs.h.
#define AOT_TIMER_SETUP 0
#define AOT_MAX_SETUP_TIMERS 8
// The timers whose setup AOT already ended.
int g_AotEndedSetupTimers[AOT_MAX_SETUP_TIMERS] = {INVALID_ENT_REFERENCE, ...};

void OpenAotSetupGates()
{
    if (!IsAotWaveRunning())
    {
        return;
    }
    char name[64];
    bool ended = false;
    int timer = -1;
    while ((timer = FindEntityByClassname(timer, "team_round_timer")) != -1)
    {
        if (!IsAotStuckSetupTimer(timer) || !RememberAotEndedSetupTimer(timer))
        {
            continue;
        }
        GetEntPropString(timer, Prop_Data, "m_iName", name, sizeof(name));
        LogMessage("AOT: %s's round timer \"%s\" never ends its setup in Mann vs. Machine; AOT ends it, so the map opens its gates", g_AotMap, name);
        AotTrace("aot_setup_gates", "timer=%s setup=%d", name, GetEntProp(timer, Prop_Send, "m_nSetupTimeLength"));
        // A cart the map brings in during the setup (payload_cart.inc).
        FireAotCartCountdowns(timer);
        // Every wave: rd_asteroid's robots are there before its gates open, so
        // they do not tell whether it did (#71), and a map put back after a won
        // wave (putback.inc) has its gates again.
        if (FindEntityByClassname(-1, "tf_logic_robot_destruction") != -1)
        {
            FireEntityOutput(timer, "On1SecRemain", timer);
        }
        FireEntityOutput(timer, "OnSetupFinished", timer);
        ended = true;
    }
    // An arena map opens its spawn doors when its arena round starts
    // (tf_logic_arena's OnArenaRoundStart), which never happens in Mann vs.
    // Machine: on arena_badlands every robot stood behind the shut door.
    int arena = FindEntityByClassname(-1, "tf_logic_arena");
    if (arena != -1 && RememberAotEndedSetupTimer(arena))
    {
        LogMessage("AOT: %s starts no arena round in Mann vs. Machine; AOT starts it, so the map opens its spawn doors", g_AotMap);
        AotTrace("aot_setup_gates", "arena=1");
        FireEntityOutput(arena, "OnArenaRoundStart", arena);
        ended = true;
    }
    if (ended)
    {
        RefreshAotNav("teamplay_setup_finished", "setup");
    }
}

// One of the map's own timers (TF2's stopwatch timer has no Hammer ID), with
// a setup time, still in it and not counting.
bool IsAotStuckSetupTimer(int timer)
{
    return GetEntProp(timer, Prop_Data, "m_iHammerID") != 0
        && GetEntProp(timer, Prop_Send, "m_nState") == AOT_TIMER_SETUP
        && GetEntProp(timer, Prop_Send, "m_nSetupTimeLength") > 0
        && (GetEntProp(timer, Prop_Send, "m_bIsDisabled") || GetEntProp(timer, Prop_Send, "m_bTimerPaused"));
}

// False when AOT already ended this timer's setup (or has no room to remember
// it, so its output never fires every second).
bool RememberAotEndedSetupTimer(int timer)
{
    int ref = AotEntRef(timer);
    int free = -1;
    for (int slot = 0; slot < AOT_MAX_SETUP_TIMERS; slot++)
    {
        if (g_AotEndedSetupTimers[slot] == ref)
        {
            return false;
        }
        if (free == -1 && EntRefToEntIndex(g_AotEndedSetupTimers[slot]) == INVALID_ENT_REFERENCE)
        {
            free = slot;
        }
    }
    if (free == -1)
    {
        return false;
    }
    g_AotEndedSetupTimers[free] = ref;
    return true;
}
