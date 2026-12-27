// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ATTACK_TIMER_INCLUDED
    #endinput
#endif
#define _AOT_ATTACK_TIMER_INCLUDED

// AOT: BLU's time while the humans attack (blu_attack.inc) is the map's own.
// A normal map comes with a team_round_timer: the time BLU has, the time each
// checkpoint adds, TF2's clock at the top of the screen, the announcer and
// overtime. In Mann vs. Machine TF2 keeps that timer switched off, and AOT
// keeps it off in every other mode (map_rules.inc). Here it runs:
//   - when a wave begins, the map's timer starts with its full time. A map
//     with a setup time has it ended first, the way TF2 does it (the time
//     between waves was the setup), so the map opens its gates by itself;
//   - the map's own logic adds the time for each checkpoint;
//   - when it runs out, the wave is lost, as RED wins a normal round then. TF2
//     holds it at zero while BLU is on a point or the cart (overtime);
//   - a King of the Hill map keeps its two team clocks (koth_clock.inc);
//   - on a map without an objective for BLU (Versus Saxton Hale, Zombie
//     Infection) there is no limit;
//   - only a map with no round time of its own (2Fort, the pd_ maps) gets a
//     timer from AOT, of aot_attack_time seconds. It is the same TF2 timer, so
//     it looks alike.
// CTF overtime is AOT's: TF2 holds a timer at zero while any intelligence is
// away from home, and AOT's marker on the objective is one that always is
// (objective.inc), so no timer would ever run out. TF2's check is switched off
// in this mode, and AOT holds the loss while RED's intelligence is away.
// Included from aot.sp.

// A map's timer shorter than this is not a round's (a door, an unlock).
#define AOT_ATTACK_TIMER_MIN 30
// One longer than this is no limit: cp_sulfur's 9999 s one only times the setup.
#define AOT_ATTACK_TIMER_MAX 3600
// The map's own logic at a wave start comes first.
#define AOT_ATTACK_TIMER_DELAY 1.0
// The name of AOT's own timer, on a map without one.
#define AOT_ATTACK_TIMER_NAME "aot_attack_timer"

ConVar g_CvarAotAttackTime;
// The timer of the running wave, from the wave's start to its end.
int g_AotAttackTimer = INVALID_ENT_REFERENCE;
// Counts the waves: a start still waiting for an older one is void.
int g_AotAttackTimerSerial;
// Time is up, but RED's intelligence is away from home.
bool g_AotAttackOvertime;

void InitAotAttackTimer()
{
    g_CvarAotAttackTime = CreateConVar("aot_attack_time", "480", "Attacking as BLU on a map without a round timer of its own: seconds BLU has in each wave to complete the objective (0: no limit). Other maps use their own timer", _, true, 0.0);
    HookEvent("mvm_begin_wave", OnAotAttackTimerWaveBegin, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_start", OnAotAttackTimerStop, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", OnAotAttackTimerStop, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", OnAotAttackTimerStop, EventHookMode_PostNoCopy);
    HookEvent("teamplay_timer_time_added", OnAotAttackTimeAdded);
    HookEntityOutput("team_round_timer", "OnFinished", OnAotAttackTimerFinished);
}

// BLU has no objective on Versus Saxton Hale and Zombie Infection maps: it
// wins by destroying every robot, however long that takes. The map's timer is
// for something else (the 160 s RED has to last on zi_woods).
bool IsAotRobotsOnlyMap()
{
    return (GetAotMapVariants() & (AOT_MAPVARIANT_VSH | AOT_MAPVARIANT_ZI)) != 0;
}

// This timer is the running wave's: map_rules.inc leaves it on.
bool IsAotAttackTimer(int timer)
{
    return timer > MaxClients && EntRefToEntIndex(g_AotAttackTimer) == timer;
}

// ---- The wave's start and end -----------------------------------------------------

public void OnAotAttackTimerWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    StopAotAttackTimer();
    if (!IsAotBluAttack() || !IsAotMvmGame())
    {
        return;
    }
    if (!IsAotKothWanted() && !IsAotRobotsOnlyMap())
    {
        int timer = AreAotMapRulesWanted() ? FindAotMapRoundTimer() : -1;
        if (timer != -1)
        {
            g_AotAttackTimer = AotEntRef(timer);
            // Its setup ends with TF2's own output, not AOT's (setup_gates.inc).
            RememberAotEndedSetupTimer(timer);
        }
    }
    CreateTimer(AOT_ATTACK_TIMER_DELAY, Timer_AotAttackTimerStart, g_AotAttackTimerSerial, TIMER_FLAG_NO_MAPCHANGE);
}

public void OnAotAttackTimerStop(Event event, const char[] name, bool dontBroadcast)
{
    StopAotAttackTimer();
}

void StopAotAttackTimer()
{
    g_AotAttackTimerSerial++;
    SetAotAttackOvertime(false);
    int timer = EntRefToEntIndex(g_AotAttackTimer);
    g_AotAttackTimer = INVALID_ENT_REFERENCE;
    if (timer == INVALID_ENT_REFERENCE)
    {
        return;
    }
    AcceptEntityInput(timer, "Disable");
    if (GetEntProp(timer, Prop_Data, "m_iHammerID") == 0)
    {
        RemoveEntity(timer);
    }
}

public Action Timer_AotAttackTimerStart(Handle handle, any serial)
{
    if (serial != g_AotAttackTimerSerial || !IsAotBluAttack() || !IsAotWaveRunning() || g_AotObjectiveReached)
    {
        return Plugin_Stop;
    }
    StopAotCtfOvertime();
    if (IsAotKothWanted())
    {
        AotTrace("aot_attack_clock", "wave=%d seconds=0 source=koth", GetAotWave());
        AotChatAll("Wave %d: hold the hill until BLU's clock runs out, or destroy every robot.", GetAotWave());
        return Plugin_Stop;
    }
    char source[8] = "map";
    bool setup;
    int timer = EntRefToEntIndex(g_AotAttackTimer);
    if (timer == INVALID_ENT_REFERENCE)
    {
        strcopy(source, sizeof(source), "aot");
        timer = IsAotRobotsOnlyMap() ? -1 : CreateAotAttackTimer();
        if (timer == -1)
        {
            AotTrace("aot_attack_clock", "wave=%d seconds=0 source=none", GetAotWave());
            if (IsAotRobotsOnlyMap())
            {
                AotChatAll("Wave %d: destroy every robot.", GetAotWave());
            }
            else
            {
                AotChatAll("Wave %d: complete BLU's objective, or destroy every robot.", GetAotWave());
            }
            return Plugin_Stop;
        }
        g_AotAttackTimer = AotEntRef(timer);
        AcceptEntityInput(timer, "Enable");
    }
    else
    {
        setup = GetEntProp(timer, Prop_Send, "m_nState") == AOT_TIMER_SETUP && GetEntProp(timer, Prop_Send, "m_nSetupTimeLength") > 0;
        AcceptEntityInput(timer, "Enable");
        if (setup)
        {
            // One second later TF2 ends the setup itself: the gates open and
            // the timer gets its full time.
            SetVariantInt(1);
            AcceptEntityInput(timer, "SetTime");
            OpenAotStageGates(timer);
        }
        else
        {
            AcceptEntityInput(timer, "Restart");
        }
    }
    int seconds = GetEntProp(timer, Prop_Send, "m_nTimerInitialLength");
    // A stage can have a shorter limit (pl_thundermountain's third).
    int most = GetEntProp(timer, Prop_Send, "m_nTimerMaxLength");
    seconds = most > 0 && most < seconds ? most : seconds;
    char name[64];
    GetEntPropString(timer, Prop_Data, "m_iName", name, sizeof(name));
    LogMessage("AOT: BLU has %d s in wave %d on %s (%s \"%s\")", seconds, GetAotWave(), g_AotMap, source[0] == 'm' ? "the map's timer" : "AOT's timer, the map has none:", name);
    AotTrace("aot_attack_clock", "wave=%d seconds=%d source=%s setup=%d timer=%s", GetAotWave(), seconds, source, setup, name);
    char time[16];
    FormatEx(time, sizeof(time), "%d:%02d", seconds / 60, seconds % 60);
    AotChatAll("Wave %d: BLU has %s to complete the objective, or destroy every robot.", GetAotWave(), time);
    return Plugin_Stop;
}

// ---- Which timer ------------------------------------------------------------------

// The map's round timer: one from the map's entity list, long enough to be a
// round's, a shown one first. -1 when the map has none. A Player Destruction
// map has no round time: its timers count down to the start (pd_mannsylvania's
// takes 30 s, #71).
int FindAotMapRoundTimer()
{
    if (GetAotMapMode() == AOT_MAPMODE_PD)
    {
        return -1;
    }
    int best = -1;
    int bestScore = -1;
    int timer = -1;
    while ((timer = FindEntityByClassname(timer, "team_round_timer")) != -1)
    {
        int length = GetEntProp(timer, Prop_Send, "m_nTimerInitialLength");
        if (GetEntProp(timer, Prop_Data, "m_iHammerID") == 0 || length < AOT_ATTACK_TIMER_MIN || length > AOT_ATTACK_TIMER_MAX)
        {
            continue;
        }
        int score = (GetEntProp(timer, Prop_Send, "m_bShowInHUD") ? 2 : 0) + (length >= 120 ? 1 : 0);
        if (score > bestScore)
        {
            best = timer;
            bestScore = score;
        }
    }
    return best;
}

// TF2's round timer, made by AOT on a map that has none; -1 without a limit.
int CreateAotAttackTimer()
{
    int seconds = g_CvarAotAttackTime.IntValue;
    if (seconds <= 0)
    {
        return -1;
    }
    int timer = CreateEntityByName("team_round_timer");
    if (timer == -1)
    {
        LogError("AOT: could not create a round timer on %s; BLU has no time limit", g_AotMap);
        return -1;
    }
    char length[16];
    IntToString(seconds, length, sizeof(length));
    DispatchKeyValue(timer, "targetname", AOT_ATTACK_TIMER_NAME);
    DispatchKeyValue(timer, "timer_length", length);
    DispatchKeyValue(timer, "max_length", "0");
    DispatchKeyValue(timer, "setup_length", "0");
    DispatchKeyValue(timer, "show_in_hud", "1");
    DispatchKeyValue(timer, "auto_countdown", "1");
    DispatchKeyValue(timer, "start_paused", "1");
    DispatchKeyValue(timer, "StartDisabled", "0");
    if (!DispatchSpawn(timer))
    {
        RemoveEntity(timer);
        LogError("AOT: could not spawn a round timer on %s; BLU has no time limit", g_AotMap);
        return -1;
    }
    ActivateEntity(timer);
    return timer;
}

// ---- Time is up -------------------------------------------------------------------

// TF2 already held the timer for a point or a cart in contest.
public void OnAotAttackTimerFinished(const char[] output, int caller, int activator, float delay)
{
    if (!IsAotAttackTimer(caller) || !IsAotBluAttack() || !IsAotWaveRunning() || g_AotObjectiveReached)
    {
        return;
    }
    if (IsAotRedIntelAway())
    {
        SetAotAttackOvertime(true);
        return;
    }
    LoseAotAttackWave();
}

// On the play modes' tick (modes.inc): overtime ends when RED's intelligence
// is home again. A capture ends the wave by itself.
void TickAotAttackTimer()
{
    if (!g_AotAttackOvertime)
    {
        return;
    }
    if (!IsAotBluAttack() || !IsAotWaveRunning() || g_AotObjectiveReached)
    {
        SetAotAttackOvertime(false);
        return;
    }
    if (!IsAotRedIntelAway())
    {
        LoseAotAttackWave();
    }
}

// BLU's time is up (or, on a hill, RED's clock ran out: koth_clock.inc). A
// round won by BLU is a failed wave in Mann vs. Machine (outcome.inc).
void LoseAotAttackWave()
{
    SetAotAttackOvertime(false);
    g_AotObjectiveReached = true;
    LogMessage("AOT: BLU's time ran out on %s in wave %d; the wave is lost", g_AotMap, GetAotWave());
    AotTrace("aot_attack_lost", "wave=%d", GetAotWave());
    AotChatAll("Time is up! BLU did not complete the objective, so the wave starts again.");
    WinAotRoundForBlu();
}

// The clock says "Overtime" while AOT holds it.
void SetAotAttackOvertime(bool on)
{
    if (g_AotAttackOvertime == on)
    {
        return;
    }
    g_AotAttackOvertime = on;
    GameRules_SetProp("m_bInOvertime", on ? 1 : 0, _, _, true);
    AotTrace("aot_attack_overtime", "on=%d", on);
}

// TF2's own check for an intelligence away from home, off until the next map
// (see the top of this file).
void StopAotCtfOvertime()
{
    int rules = FindEntityByClassname(-1, "tf_gamerules");
    if (rules == -1)
    {
        rules = GetAotObjectiveResource();
    }
    if (rules != -1)
    {
        RunAotScript(rules, "SetOvertimeAllowedForCTF(false)");
    }
}

public void OnAotAttackTimeAdded(Event event, const char[] name, bool dontBroadcast)
{
    if (IsAotAttackTimer(event.GetInt("timer")))
    {
        AotTrace("aot_attack_time_added", "wave=%d seconds=%d", GetAotWave(), event.GetInt("seconds_added"));
    }
}
