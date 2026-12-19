// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_ARENA_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_ARENA_INCLUDED

// Arena (#71): robots take the single control point once it unlocks.
// The official mode (tf_logic_arena): one life per round, one neutral point in
// the middle that unlocks the logic's CapEnableDelay seconds after the round
// starts (tf_arena_override_cap_enable_time above 0 replaces it). A team wins
// by killing the whole other team or by capturing the point; the logic fires
// OnCapEnabled as the point opens.
// What AOT does here, with the robots attacking:
//   - the map runs as Mann vs. Machine (missions.inc sets TF2's game type), so
//     TF2's Arena rules are off: players respawn in respawn waves as on any
//     MvM map, and a team wiped out ends nothing. The wave goes on until the
//     robots are all destroyed or they take the point. A one-life wave against
//     a whole mission of robots could not be won, and a robot side wiped out
//     between two of the mission's spawns is not the end of a wave;
//   - the point's Arena timer runs only in an Arena round, which never starts
//     in Mann vs. Machine, so AOT runs it: every wave starts with the point
//     locked and counting down the map's delay (the HUD shows the countdown),
//     and as it unlocks AOT fires the logic's OnCapEnabled for the map's own
//     announcement and doors;
//   - before it unlocks the robots fight as on every map with one point (the
//     marker on the point, robot_goal.inc); once it unlocks the marker is the
//     Arena point ("arena"), so they go there and stand in it to capture it;
//   - a capture by the attacking side in a wave is the attackers' objective
//     (AotAttackersReachedObjective, "arena"): the wave is lost the MvM way.
//     The point master's own win is off on AOT maps (map_rules.inc);
//   - the humans block it the stock way: anyone of theirs in the capture area
//     stops the robots' capture, and they may take the point themselves, which
//     only makes the robots capture it back from them. Every wave starts with
//     the point neutral again (map_rules.inc) and a lost wave restarts the
//     round.
// With the humans attacking as BLU (blu_attack.inc) their capture wins them
// the wave, and the robots go to the point to hold it.
// Owned by the Arena helper. Called from mode_goals.inc only on this mode.
// Included from aot.sp, after outcome.inc.

// The objective's name for outcome.inc, and the marker's kind (objective.inc
// keeps 7 characters).
#define AOT_ARENA_OBJECTIVE "arena"
#define AOT_ARENA_KIND "arena"

// This map runs the Arena goal: TickAotArena ran since the map started.
bool g_AotArenaActive;
bool g_AotArenaHooked;
// The point AOT locked at this wave's start and has not seen unlock yet.
bool g_AotArenaCounting;
float g_AotArenaWaveAt;
float g_NextAotArenaTraceAt;
ConVar g_CvarAotArenaOverride;

// ---- The point ---------------------------------------------------------------------

// The Arena point: the map's control point with the lowest index, or -1.
int FindAotArenaPoint()
{
    int best = -1;
    int bestIndex = -1;
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
        if (index >= 0 && index < AOT_MAX_POINTS && (best == -1 || index < bestIndex))
        {
            best = point;
            bestIndex = index;
        }
    }
    return best;
}

bool IsAotArenaPointLocked(int resource, int index)
{
    return GetEntProp(resource, Prop_Send, "m_bCPLocked", _, index) != 0;
}

// Seconds from the round start to the point's unlock, as TF2 counts them when
// an Arena round starts (CTFGameRules, m_flCapturePointEnableTime).
float GetAotArenaDelay()
{
    if (g_CvarAotArenaOverride == null)
    {
        g_CvarAotArenaOverride = FindConVar("tf_arena_override_cap_enable_time");
    }
    if (g_CvarAotArenaOverride != null && g_CvarAotArenaOverride.FloatValue > 0.0)
    {
        return g_CvarAotArenaOverride.FloatValue;
    }
    int logic = FindEntityByClassname(-1, "tf_logic_arena");
    return logic != -1 ? GetEntPropFloat(logic, Prop_Data, "m_flTimeToEnableCapPoint") : 0.0;
}

// ---- Events ------------------------------------------------------------------------

void HookAotArenaEvents()
{
    if (g_AotArenaHooked)
    {
        return;
    }
    g_AotArenaHooked = true;
    HookEvent("mvm_begin_wave", OnAotArenaWaveBegin, EventHookMode_PostNoCopy);
    HookEvent("teamplay_point_unlocked", OnAotArenaPointUnlocked);
    HookEvent("teamplay_point_captured", OnAotArenaPointCaptured);
    HookEvent("teamplay_capture_blocked", OnAotArenaCaptureBlocked);
}

// A wave starts as the map's Arena round: the point locked for the map's delay.
public void OnAotArenaWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    int point = FindAotArenaPoint();
    if (!g_AotArenaActive || !AreAotMapRulesWanted() || point == -1)
    {
        return;
    }
    float delay = GetAotArenaDelay();
    int seconds = RoundToCeil(delay);
    g_AotArenaCounting = true;
    g_AotArenaWaveAt = GetGameTime();
    SetVariantInt(1);
    AcceptEntityInput(point, "SetLocked");
    // 0 or less unlocks it at once, which ends the countdown here.
    SetVariantInt(seconds);
    AcceptEntityInput(point, "SetUnlockTime");
    AotTrace("aot_arena_lock", "wave=%d point=%d index=%d delay=%.1f unlock_in=%d", GetAotWave(), point, GetEntProp(point, Prop_Data, "m_iPointIndex"),
        delay, seconds);
}

// The countdown is over: the map hears it as from its Arena logic.
public void OnAotArenaPointUnlocked(Event event, const char[] name, bool dontBroadcast)
{
    if (!g_AotArenaActive || !g_AotArenaCounting)
    {
        return;
    }
    g_AotArenaCounting = false;
    float after = GetGameTime() - g_AotArenaWaveAt;
    int logic = FindEntityByClassname(-1, "tf_logic_arena");
    if (logic != -1)
    {
        FireEntityOutput(logic, "OnCapEnabled", logic);
    }
    LogMessage("AOT: the Arena point of %s unlocked %.0f s into wave %d; the robots go for it", g_AotMap, after, GetAotWave());
    AotTrace("aot_arena_unlock", "wave=%d cp=%d after=%.1f logic=%d", GetAotWave(), event.GetInt("cp"), after, logic);
}

// A capture of the Arena point: the attacking side's in a wave is their objective.
public void OnAotArenaPointCaptured(Event event, const char[] name, bool dontBroadcast)
{
    int point = FindAotArenaPoint();
    if (!g_AotArenaActive || point == -1 || event.GetInt("cp") != GetEntProp(point, Prop_Data, "m_iPointIndex"))
    {
        return;
    }
    int team = event.GetInt("team");
    // One character per capping player, each a client index.
    char cappers[MAXPLAYERS + 1];
    event.GetString("cappers", cappers, sizeof(cappers));
    int capper = cappers[0];
    if (!IsAotClient(capper))
    {
        capper = -1;
    }
    AotTrace("aot_arena_cap", "wave=%d team=%d cappers=%d capper=%d robot=%d running=%d", GetAotWave(), team, strlen(cappers), capper,
        capper != -1 && IsAotRobot(capper), IsAotWaveRunning());
    if (team != GetAotAttackSide() || !IsAotWaveRunning())
    {
        return;
    }
    LogMessage("AOT: %s captured the Arena point on %s in wave %d", capper == -1 ? "the attackers" : (IsAotRobot(capper) ? "the robots" : "a human"),
        g_AotMap, GetAotWave());
    AotAttackersReachedObjective(capper, FindAotCaptureArea(point), AOT_ARENA_OBJECTIVE);
}

// A defender stopped a capture of the point (TF2 sends it for a capper killed
// on it, or a block of a capture under way).
public void OnAotArenaCaptureBlocked(Event event, const char[] name, bool dontBroadcast)
{
    if (g_AotArenaActive)
    {
        int blocker = event.GetInt("blocker");
        AotTrace("aot_arena_block", "wave=%d cp=%d blocker=%d team=%d victim=%d", GetAotWave(), event.GetInt("cp"), blocker,
            IsAotClient(blocker) ? GetClientTeam(blocker) : -1, event.GetInt("victim"));
    }
}

// ---- The goal ----------------------------------------------------------------------

// Where the robots' marker goes on this mode and what it is. False hands the
// robots back to the usual goal (robot_goal.inc): while the point is locked,
// and between waves.
bool FindAotArenaGoal(float origin[3], char[] kind, int maxlen)
{
    int point = FindAotArenaPoint();
    int resource = GetAotObjectiveResource();
    if (point == -1 || resource == -1 || !IsAotWaveRunning())
    {
        return false;
    }
    int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
    if (IsAotArenaPointLocked(resource, index) || !GetAotPointGoalOrigin(index, origin))
    {
        return false;
    }
    strcopy(kind, maxlen, AOT_ARENA_KIND);
    return true;
}

// ---- The tick ----------------------------------------------------------------------

// Every AOT tick (0.5 s) while this mode's map runs: objective state, wave loss.
void TickAotArena()
{
    g_AotArenaActive = true;
    if (!g_AotRuntime || !IsAotMvmGame())
    {
        return;
    }
    HookAotArenaEvents();
    if (IsAotWaveRunning() && AotDue(g_NextAotArenaTraceAt, 5.0))
    {
        TraceAotArena();
    }
}

// For a test: the point's lock, owner and capture, and who stands in it.
void TraceAotArena()
{
    int point = FindAotArenaPoint();
    int resource = GetAotObjectiveResource();
    if (point == -1 || resource == -1)
    {
        return;
    }
    int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
    float unlockAt = GetEntPropFloat(resource, Prop_Send, "m_flUnlockTimes", index);
    float left = unlockAt > 0.0 ? unlockAt - GetGameTime() : 0.0;
    AotTrace("aot_arena", "wave=%d t=%.0f locked=%d unlock_in=%.0f owner=%d capping=%d blocked=%d perc=%.2f attackers_on=%d defenders_on=%d goal=%s",
        GetAotWave(), GetGameTime() - g_AotArenaWaveAt, IsAotArenaPointLocked(resource, index), left > 0.0 ? left : 0.0,
        GetEntProp(resource, Prop_Send, "m_iOwner", _, index), GetEntProp(resource, Prop_Send, "m_iCappingTeam", _, index),
        GetEntProp(resource, Prop_Send, "m_bBlocked", _, index), GetEntPropFloat(resource, Prop_Send, "m_flLazyCapPerc", index),
        GetEntProp(resource, Prop_Send, "m_iNumTeamMembers", _, index + GetAotAttackSide() * AOT_MAX_POINTS),
        GetEntProp(resource, Prop_Send, "m_iNumTeamMembers", _, index + GetAotDefendTeam() * AOT_MAX_POINTS),
        g_AotMarkerGoal[0] != '\0' ? g_AotMarkerGoal : "player");
}

// Map end: forget everything this mode kept.
void ResetAotArena()
{
    g_AotArenaActive = false;
    g_AotArenaCounting = false;
    g_AotArenaWaveAt = 0.0;
    g_NextAotArenaTraceAt = 0.0;
}
