// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of AOT's control point work, bots only (sv_lan 1), run by
// tools/cp-lane-win.sh. Stand-in bots count as humans (aot_test_human) and
// take no damage. Three modes (-aot_cp_test_mode):
//   spread (#68), the humans on RED and the robots attacking: one stand-in
//     readies up and stays in RED's spawn. Each second of the wave the robots
//     standing on (or within SPREAD_MARGIN of) each point the robots do not own
//     are counted. It passes when robots stood on 2 or more points at once on
//     3 or more looks, and AOT's robot_spread trace planned 2 or more points.
//     Watches -aot_cp_test_watch s of waves (default 300); a lost wave (the
//     robots took every point) is played again.
//   rules (#96), the humans attacking as BLU with AOT's default settings:
//     three stand-ins (a Scout, then two Soldiers) ready up and go onto the
//     humans' next point (the first one AOT slows, cp_cap_time) as the wave
//     starts. AOT's gate must ask for no robots (cp_gate need=0) and hold no
//     point (no cp_hold), also after the capture, and the point must be open
//     to them at once. They kill only the robots on the point until they
//     capture it. The capture time, the cappers and the decay are checked as
//     in the gate mode.
//     On an attack/defend map (cp_dustbowl) AOT's time is aot_cp_ad_cap_time
//     and no more, the third stand-in counts, and the decay is the map's (#102).
//   gate (#79), the same with the gate on (aot_cp_gate_share_max above 0): at
//     the wave's start AOT's gate must shut (trace
//     cp_gate state=shut need>0) and hold the humans' next point (cp_hold). The
//     stand-ins go onto that point; for 14 s the point must stay shut to them
//     (m_bTeamCanCap 0, no capture, the HUD lock where the robots own it). Then
//     they kill every robot until the gate opens (cp_gate state=open), the lock
//     must be off, and from then on they kill only the robots on the point
//     until they capture it. The capture must take at least 0.8 of the time
//     2 cappers need at AOT's capture time (cp_cap_time trace), the Scout and
//     the third stand-in must count 1 and 0 (cp_capper added=-1), the gate
//     must shut again after the capture, and the decay must be set (cp_decay).
// One line, then the server quits:
//   [CPTEST] RESULT mode=<mode> map=<map> ... pass=<0|1> failed=<checks>

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <tf2>
#include <tf2_stocks>
#include <aot>

#define MODE_SPREAD 0
#define MODE_RULES 1
#define MODE_GATE 2
#define STAND_INS 3
#define JOIN_AFTER 8
#define READY_AT 20
#define FORCE_AFTER 90
#define GIVE_UP_AFTER 200
#define SPREAD_MARGIN 150.0
#define SPREAD_ENOUGH 20
#define PAUSE_AT 5
#define PLACE_AT 4
#define SHUT_LOOK_FROM 8
#define SHUT_LOOK_TO 22
#define GATE_LIMIT 300
#define CAPTURE_LIMIT 300
#define AFTER_LOOK 6

#define STEP_WAIT 0
#define STEP_PLAY 1
#define STEP_DONE 2

#define PHASE_SHUT 0
#define PHASE_CAPTURE 1
#define PHASE_AFTER 2

char g_ModeNames[][] = { "spread", "rules", "gate" };
char g_Names[STAND_INS][16] = { "CP Scout", "CP One", "CP Two" };

int g_Mode;
int g_Step;
int g_Ticks;
int g_StepTicks;
int g_PhaseTicks;
int g_Phase;
bool g_Mission;
int g_HumanTeam;
int g_StandIn[STAND_INS];
int g_Waves;
int g_Lost;
int g_PlayedTicks;
int g_RobotDeaths;
int g_Placed;
// Spread (#68).
int g_SpreadLooks;
int g_SpreadMost;
int g_SpreadTicks;
int g_TraceOpenMost;
int g_SpreadPlans;
int g_HoldPlans;
int g_RobotCaptures;
// Rules (#96) and gate (#79). The most robots any gate asked for, the points
// it held and the times it was worked out after the capture.
int g_NeedMost = -1;
int g_Holds;
int g_AfterGate;
int g_GateNeed = -1;
int g_GateOpened;
int g_ShutAgain;
int g_Target = -1;
bool g_HasSpot;
float g_Spot[3];
int g_RobotsOwned = -1;
int g_ShutLooks;
int g_CanCapShut;
int g_HudLockedLooks;
int g_CappingShut;
int g_CapturedShut;
int g_HudAfter = -1;
int g_CanCapAfter = -1;
float g_Scale;
float g_ScaledTime;
float g_CapStart = -1.0;
float g_CapTook = -1.0;
float g_CapWant;
int g_ScoutLimited;
int g_ThirdLimited;
int g_CapperTraces;
float g_Decay = -1.0;
int g_RoundMode;

#include "aot_cp_test/points.inc"
#include "aot_cp_test/standins.inc"
#include "aot_cp_test/traces.inc"

public Plugin myinfo =
{
    name = "AOT control point test",
    author = "AOT contributors",
    description = "Bots-only in-game test of the robots' spread over control points and AOT's control point rules",
    version = "1",
    url = ""
};

public void OnPluginStart()
{
    char mode[16];
    GetCommandLineParam("-aot_cp_test_mode", mode, sizeof(mode), "spread");
    g_Mode = StrEqual(mode, "rules") ? MODE_RULES : StrEqual(mode, "gate") ? MODE_GATE : MODE_SPREAD;
    HookEvent("mvm_begin_wave", Event_WaveBegin, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", Event_WaveFailed, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", Event_WaveComplete, EventHookMode_PostNoCopy);
    HookEvent("teamplay_point_captured", Event_Captured);
    HookEvent("player_death", Event_Death);
}

public void OnMapStart()
{
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    g_HumanTeam = AOT_GetHumanTeam();
    PrintToServer("[CPTEST] mission loaded mode=%s map=%s mission=%s human_team=%d points=%d", g_ModeNames[g_Mode], map, popfile, g_HumanTeam, PointCount());
    ServerCommand("tf_mvm_min_players_to_start 1");
}

// ---- Events ---------------------------------------------------------------------

public void Event_WaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    if (g_Step != STEP_WAIT)
    {
        return;
    }
    g_Waves++;
    PrintToServer("[CPTEST] wave begins (attempt %d)", g_Waves);
    g_Step = STEP_PLAY;
    g_StepTicks = 0;
    NextPhase(PHASE_SHUT);
}

public void Event_WaveFailed(Event event, const char[] name, bool dontBroadcast)
{
    if (g_Step != STEP_PLAY)
    {
        return;
    }
    g_Lost++;
    PrintToServer("[CPTEST] wave lost after %d s; played again", g_StepTicks);
    if (g_Mode != MODE_SPREAD)
    {
        // The test starts over: a new gate, a new next point.
        g_GateNeed = -1;
        g_Target = -1;
        g_HasSpot = false;
        g_CapStart = -1.0;
    }
    g_Step = STEP_WAIT;
    g_StepTicks = 0;
}

public void Event_WaveComplete(Event event, const char[] name, bool dontBroadcast)
{
    if (g_Step == STEP_PLAY)
    {
        PrintToServer("[CPTEST] wave won after %d s", g_StepTicks);
        Finish(g_Mode != MODE_SPREAD && g_Phase != PHASE_AFTER ? "the wave ended before the capture" : "");
    }
}

public void Event_Captured(Event event, const char[] name, bool dontBroadcast)
{
    int team = event.GetInt("team");
    int index = event.GetInt("cp");
    if (g_Step != STEP_PLAY)
    {
        return;
    }
    PrintToServer("[CPTEST] team %d took point %d, %d s into the wave", team, index, g_StepTicks);
    if (team == RobotSide())
    {
        g_RobotCaptures++;
        return;
    }
    if (g_Mode == MODE_SPREAD || team != g_HumanTeam)
    {
        return;
    }
    if (g_Phase == PHASE_SHUT)
    {
        g_CapturedShut++;
    }
    else if (g_Phase == PHASE_CAPTURE && index == g_Target)
    {
        g_CapTook = g_CapStart >= 0.0 ? GetGameTime() - g_CapStart : 0.0;
        g_CapWant = CaptureWant(index);
        PrintToServer("[CPTEST] the stand-ins took point %d in %.1f s; at AOT's time %.2f they need %.1f s (the map wants %d players)", index, g_CapTook, g_ScaledTime, g_CapWant, RequiredCappers(index));
        NextPhase(PHASE_AFTER);
    }
}

// TF2's time for 2 cappers, or all three on an attack/defend map (mp_capstyle 1:
// the second adds half a player, the third a third)
// at the capture time AOT set: the map's time x2 x the cappers it needs.
float CaptureWant(int index)
{
    int required = RequiredCappers(index);
    ConVar style = FindConVar("mp_capstyle");
    if (style != null && style.IntValue == 0)
    {
        return g_ScaledTime;
    }
    int most = g_RoundMode == 3 ? STAND_INS : 2;
    int cappers = required > most ? required : most;
    float rate;
    for (int player = 1; player <= cappers; player++)
    {
        rate += 1.0 / float(player);
    }
    return g_ScaledTime * 2.0 * float(required) / rate;
}

// ---- The tick -------------------------------------------------------------------

void NextPhase(int phase)
{
    g_Phase = phase;
    g_PhaseTicks = 0;
}

public Action Timer_Tick(Handle timer)
{
    if (g_Step == STEP_DONE)
    {
        return Plugin_Stop;
    }
    g_Ticks++;
    g_StepTicks++;
    g_PhaseTicks++;
    if (!g_Mission)
    {
        return g_Ticks >= GIVE_UP_AFTER ? Finish("no mission loaded") : Plugin_Continue;
    }
    if (g_Ticks >= GetCommandLineParamInt("-aot_cp_test_seconds", 1200))
    {
        return Finish("out of time");
    }
    if (g_Ticks >= JOIN_AFTER)
    {
        JoinStandIns();
    }
    if (g_Step == STEP_WAIT)
    {
        if (g_StepTicks >= READY_AT && g_StepTicks % 5 == 0)
        {
            ReadyStandIns();
        }
        if (g_StepTicks == FORCE_AFTER)
        {
            PrintToServer("[CPTEST] no wave yet; starting the round");
            GameRules_SetPropFloat("m_flRestartRoundTime", GetGameTime());
        }
        return g_StepTicks >= GIVE_UP_AFTER ? Finish("no wave began") : Plugin_Continue;
    }
    g_PlayedTicks++;
    return g_Mode != MODE_SPREAD ? TickRules() : TickSpread();
}

Action TickSpread()
{
    LookAtSpread();
    if (g_SpreadTicks >= SPREAD_ENOUGH || g_PlayedTicks >= GetCommandLineParamInt("-aot_cp_test_watch", 300))
    {
        return Finish("");
    }
    return Plugin_Continue;
}

Action TickRules()
{
    if (g_StepTicks % 10 == PAUSE_AT)
    {
        PauseRoundTimers();
    }
    if (g_Target == -1)
    {
        if (g_Mode == MODE_RULES)
        {
            return g_StepTicks >= 15 ? Finish("AOT slowed no point for the humans") : Plugin_Continue;
        }
        return g_StepTicks >= 15 ? Finish(g_GateNeed > 0 ? "the gate held no point" : "the gate never shut") : Plugin_Continue;
    }
    PlaceStandIns(g_Target, g_Phase == PHASE_SHUT ? PLACE_AT : 0);
    int humans = g_HumanTeam;
    int canCap = PointArray("m_bTeamCanCap", g_Target + humans * MAX_POINTS);
    int locked = PointArray("m_bCPLocked", g_Target);
    int capping = PointArray("m_iCappingTeam", g_Target);
    switch (g_Phase)
    {
        case PHASE_SHUT:
        {
            if (g_PhaseTicks >= SHUT_LOOK_FROM && g_PhaseTicks <= SHUT_LOOK_TO)
            {
                g_ShutLooks++;
                g_CanCapShut += canCap ? 1 : 0;
                g_HudLockedLooks += locked ? 1 : 0;
                g_CappingShut += capping == humans ? 1 : 0;
            }
            if (g_PhaseTicks == SHUT_LOOK_TO)
            {
                PrintToServer("[CPTEST] gate shut: %d looks, humans could cap %d, HUD lock %d, capturing %d", g_ShutLooks, g_CanCapShut, g_HudLockedLooks, g_CappingShut);
            }
            if (g_PhaseTicks > SHUT_LOOK_TO)
            {
                KillRobots(-1);
            }
            if (g_PhaseTicks >= GATE_LIMIT)
            {
                return Finish("the gate never opened");
            }
        }
        case PHASE_CAPTURE:
        {
            if (g_PhaseTicks == 2)
            {
                g_HudAfter = locked;
                g_CanCapAfter = canCap;
                PrintToServer("[CPTEST] point open: humans can cap %d, HUD lock %d", canCap, locked);
            }
            KillRobots(g_Target);
            if (capping == humans && g_CapStart < 0.0)
            {
                g_CapStart = GetGameTime();
                PrintToServer("[CPTEST] the stand-ins capture point %d", g_Target);
            }
            if (g_PhaseTicks >= CAPTURE_LIMIT)
            {
                return Finish("no capture");
            }
        }
        case PHASE_AFTER:
        {
            if (g_PhaseTicks >= AFTER_LOOK)
            {
                return Finish("");
            }
        }
    }
    return Plugin_Continue;
}

// ---- The result ---------------------------------------------------------------------

void Fail(char[] failed, int maxlen, bool bad, const char[] check)
{
    if (bad)
    {
        StrCat(failed, maxlen, check);
        StrCat(failed, maxlen, ",");
    }
}

Action Finish(const char[] stopped)
{
    if (g_Step == STEP_DONE)
    {
        return Plugin_Stop;
    }
    g_Step = STEP_DONE;
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    char failed[256];
    Fail(failed, sizeof(failed), g_Waves == 0, "waves");
    if (stopped[0] != '\0')
    {
        PrintToServer("[CPTEST] stopped: %s", stopped);
        Fail(failed, sizeof(failed), true, "stopped");
    }
    if (g_Mode == MODE_SPREAD)
    {
        Fail(failed, sizeof(failed), g_SpreadMost < 2 || g_SpreadTicks < 3, "robots_on_2_points");
        Fail(failed, sizeof(failed), g_TraceOpenMost < 2, "spread_plan");
    }
    else
    {
        // AOT's mode 3: the humans attack on an attack/defend map.
        bool ad = g_RoundMode == 3;
        ConVar capTime = FindConVar(ad ? "aot_cp_ad_cap_time" : "aot_cp_cap_time");
        float least = capTime != null ? capTime.FloatValue : 4.0;
        if (g_Mode == MODE_RULES)
        {
            Fail(failed, sizeof(failed), g_NeedMost != 0 || g_Holds > 0, "gate_off");
            Fail(failed, sizeof(failed), g_Target == -1, "target");
            Fail(failed, sizeof(failed), g_HudAfter == 1 || g_CanCapAfter != 1, "point_open");
            Fail(failed, sizeof(failed), g_AfterGate == 0, "gate_off_after");
        }
        else
        {
            Fail(failed, sizeof(failed), g_GateNeed <= 0, "gate_shut");
            Fail(failed, sizeof(failed), g_Target == -1, "hold");
            Fail(failed, sizeof(failed), g_ShutLooks == 0 || g_CanCapShut > 0 || g_CappingShut > 0 || g_CapturedShut > 0, "shut");
            Fail(failed, sizeof(failed), g_RobotsOwned == 1 && g_HudLockedLooks < g_ShutLooks, "hud_lock");
            Fail(failed, sizeof(failed), g_GateOpened != 1 || g_HudAfter == 1 || g_CanCapAfter != 1, "gate_open");
            Fail(failed, sizeof(failed), g_ShutAgain != 1, "shut_again");
        }
        Fail(failed, sizeof(failed), g_Scale < least - 0.01 || (ad && g_Scale > least + 0.01), "cap_time");
        // AOT counts 2 on a 5CP point, or as many as the map wants there
        // (cp_granary's middle): the third stand-in is left out only below 3.
        bool allCount = ad || RequiredCappers(g_Target) >= STAND_INS;
        Fail(failed, sizeof(failed), g_ScoutLimited == 0 || (g_ThirdLimited == 0) != allCount, "cappers");
        Fail(failed, sizeof(failed), g_CapTook < 0.0 || g_CapTook + 1.0 < 0.8 * g_CapWant, "capture");
        Fail(failed, sizeof(failed), !ad && g_Decay <= 0.0, "decay");
    }
    int length = strlen(failed);
    bool pass = length == 0;
    if (pass)
    {
        strcopy(failed, sizeof(failed), "none");
    }
    else
    {
        failed[length - 1] = '\0';
    }
    if (g_Mode == MODE_SPREAD)
    {
        PrintToServer("[CPTEST] RESULT mode=spread map=%s waves=%d lost=%d played=%d looks=%d most_points_with_robots=%d looks_with_2=%d plan_open_most=%d plans=%d robot_captures=%d robot_deaths=%d pass=%d failed=%s",
            map, g_Waves, g_Lost, g_PlayedTicks, g_SpreadLooks, g_SpreadMost, g_SpreadTicks, g_TraceOpenMost, g_SpreadPlans, g_RobotCaptures, g_RobotDeaths, pass, failed);
    }
    else
    {
        PrintToServer("[CPTEST] RESULT mode=%s map=%s waves=%d lost=%d need_most=%d holds=%d need=%d target=%d robots_own=%d shut_looks=%d can_cap_shut=%d hud_locked=%d capping_shut=%d captured_shut=%d opened=%d hud_after=%d can_cap_after=%d scale=%.2f time=%.2f took=%.1f want=%.1f scout_limited=%d third_limited=%d capper_traces=%d shut_again=%d decay=%.0f hold_plans=%d robot_deaths=%d placed=%d pass=%d failed=%s",
            g_ModeNames[g_Mode], map, g_Waves, g_Lost, g_NeedMost, g_Holds, g_GateNeed, g_Target, g_RobotsOwned, g_ShutLooks, g_CanCapShut, g_HudLockedLooks, g_CappingShut, g_CapturedShut, g_GateOpened, g_HudAfter, g_CanCapAfter,
            g_Scale, g_ScaledTime, g_CapTook, g_CapWant, g_ScoutLimited, g_ThirdLimited, g_CapperTraces, g_ShutAgain, g_Decay, g_HoldPlans, g_RobotDeaths, g_Placed, pass, failed);
    }
    CreateTimer(3.0, Timer_Quit, _, TIMER_FLAG_NO_MAPCHANGE);
    return Plugin_Stop;
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
