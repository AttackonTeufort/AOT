// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MAP_RULES_INCLUDED
    #endinput
#endif
#define _AOT_MAP_RULES_INCLUDED

// AOT: a normal map's own ways to end a round, switched off on AOT maps.
// In Mann vs. Machine every round end loses the wave, whoever wins it: the
// round restarts and TF2 restores the checkpoint (CPopulationManager::
// Initialize, called on every round start). A normal map still has its own
// rules, so without this RED would "win" a wave and lose it, or a clock would
// end it:
//   - five control points and payload: a team that owns all points wins
//     (team_control_point_master, team_control_point_round);
//   - King of the Hill: the team holding the hill when its clock runs out wins
//     (also through the control point master);
//   - round timers: a map's team_round_timer fires a game_round_win when it
//     runs out (Badlands and Foundry: a stalemate after 10 and 8 minutes;
//     Upward: RED wins after 5.5 minutes);
//   - CTF: tf_flag_caps_per_round captures win the round.
// What AOT does, every round (TF2 makes these entities again on each round
// restart) and once a second, since map logic can switch things back:
//   - every control point master and round gets cpm/cpr_restrict_team_cap_win
//     1: nobody wins by owning all points. Taking RED's base point is the
//     attackers' objective instead (outcome.inc);
//   - the map's own game_round_win entities are removed, so nothing the map
//     does (a timer running out, a relay) can end the round;
//   - the map's round timers are switched off once their setup time is over,
//     as mvm_ maps do with theirs (their setup still opens the map's doors;
//     a setup the game keeps paused is ended by AOT, setup_gates.inc),
//     and so is RED's King of the Hill clock; they would only count down to
//     an end that no longer comes. BLU's King of the Hill clock stays: it is
//     the attackers' objective (koth_clock.inc). With the humans attacking
//     as BLU the map's timer is BLU's time in each wave and runs
//     (attack_timer.inc), and so do both King of the Hill clocks;
//   - RED cannot capture the points BLU owns at the start (on symmetrical
//     maps such as Badlands). The robots come from BLU's side; RED defends
//     and may take the middle back, but not BLU's spawn points.
// Reversed (robot_team.inc) the robots are RED: RED's clock is theirs, BLU's
// is switched off, and BLU cannot capture the points RED owns at the start.
// A side switch hands the lock back (UnlockAotHumanPoints).
// A capture between waves loses nothing (outcome.inc), and every
// control point goes back to its owner from the map at each wave start and
// end, as the bomb goes home: each wave starts from the map's own layout.
// A payload map's cart, checkpoints and the rooms and doors they move go back
// to the start too: a lost wave restarts the round (the game_round_win in
// outcome.inc resets the map), and after a won wave AOT puts them back by
// itself (payload_reset.inc), so every wave starts at the beginning of the
// track. On a map with stages (attack_stages.inc) the points of the stages
// before the one being played are BLU's. CTF captures are set
// back to zero at each wave start and after each capture (outcome.inc).
// mvm_ maps are made for Mann vs. Machine and keep their rules.
// Included from aot.sp.

// MAX_CONTROL_POINTS in the SDK: the size of the objective resource's point
// arrays.
#define AOT_MAX_POINTS 8
// RT_STATE_NORMAL in the SDK's shareddefs.h: a round timer past its setup time.
#define AOT_TIMER_NORMAL 1
// Capture areas AOT locked from the humans' team, and that team.
#define AOT_MAX_LOCKED_AREAS 16
int g_AotLockedAreas[AOT_MAX_LOCKED_AREAS] = {INVALID_ENT_REFERENCE, ...};
int g_AotLockedTeam[AOT_MAX_LOCKED_AREAS];
// Points AOT puts back while it does it: their outputs are not captures.
bool g_AotResettingPoints;
float g_NextAotMapRulesAt;

void InitAotMapRules()
{
    HookEvent("teamplay_round_start", OnAotMapRulesRoundStart, EventHookMode_PostNoCopy);
    HookEvent("mvm_begin_wave", OnAotMapRulesWaveBegin, EventHookMode_PostNoCopy);
}

// A normal map that AOT turned into Mann vs. Machine. Asks the game rules, so
// not while the map's entities spawn (outcome.inc waits a frame for that).
bool AreAotMapRulesWanted()
{
    return g_AotPlanned && !IsAotMvmMap() && IsAotMvmGame();
}

// ---- Events and the tick ----------------------------------------------------------

public void OnAotMapRulesRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    if (AreAotMapRulesWanted())
    {
        ApplyAotMapRules("round_start");
    }
}

public void OnAotMapRulesWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    if (!AreAotMapRulesWanted())
    {
        return;
    }
    ApplyAotMapRules("wave_start");
    ResetAotControlPoints("wave_start");
    ResetAotKothClocks(true);
    ResetAotFlagCaptures();
}

// mvm_wave_complete and mvm_wave_failed (modes.inc). A failed wave restarts
// the round, which puts every point back by itself.
void OnAotMapRulesWaveEnd(const char[] name)
{
    if (AreAotMapRulesWanted() && StrEqual(name, "mvm_wave_complete"))
    {
        ResetAotControlPoints("wave_complete");
        ResetAotKothClocks(false);
    }
}

void TickAotMapRules()
{
    TickAotKothClock();
    if (AreAotMapRulesWanted() && AotDue(g_NextAotMapRulesAt, 1.0))
    {
        ApplyAotMapRules("tick");
        OpenAotSetupGates();
    }
}

// Everything below is safe to repeat: it only acts on what is not off yet.
void ApplyAotMapRules(const char[] when)
{
    int restricted = RestrictAotCapWins();
    int removed = RemoveAotMapRoundWins();
    int timers = StopAotMapTimers();
    int locked = LockAotRobotPointsFromHumans();
    if (restricted + removed + timers + locked == 0)
    {
        return;
    }
    AotTrace("aot_map_rules", "when=%s cap_wins=%d round_wins=%d timers=%d locked=%d", when, restricted, removed, timers, locked);
}

// ---- The rules --------------------------------------------------------------------

// cpm_restrict_team_cap_win / cpr_restrict_team_cap_win 1: no team wins by
// owning all points (CheckWinConditions in team_control_point_master.cpp and
// team_control_point_round.cpp).
int RestrictAotCapWins()
{
    static const char classes[][] = { "team_control_point_master", "team_control_point_round" };
    int changed;
    for (int index = 0; index < sizeof(classes); index++)
    {
        int entity = -1;
        while ((entity = FindEntityByClassname(entity, classes[index])) != -1)
        {
            if (GetEntProp(entity, Prop_Data, "m_iInvalidCapWinner") != 1)
            {
                SetEntProp(entity, Prop_Data, "m_iInvalidCapWinner", 1);
                changed++;
            }
        }
    }
    return changed;
}

// The map's own game_round_win entities: those from the map's entity list
// have a Hammer ID. AOT's own (outcome.inc) and other plugins' have none.
int RemoveAotMapRoundWins()
{
    int removed;
    char name[64];
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "game_round_win")) != -1)
    {
        if (GetEntProp(entity, Prop_Data, "m_iHammerID") == 0)
        {
            continue;
        }
        GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
        LogMessage("AOT: %s's game_round_win \"%s\" (team %d) removed; AOT decides how a wave ends", g_AotMap, name, GetEntProp(entity, Prop_Send, "m_iTeamNum"));
        RemoveEntity(entity);
        removed++;
    }
    return removed;
}

// The map's round timers once their setup time is over, and outside a wave the
// humans' King of the Hill clock. In a wave koth_clock.inc runs both of the
// hill's clocks: a Disable here would hold the humans' back every second.
// With the humans attacking, the running wave's timer is BLU's time
// (attack_timer.inc), and the hill's other clock is the robots'.
// Disable pauses a timer and takes it off the HUD; the hill's capture outputs
// resume a clock, so they are checked again every second.
int StopAotMapTimers()
{
    int stopped;
    int redKoth = GameRules_GetPropEnt(IsAotReversed() ? "m_hBlueKothTimer" : "m_hRedKothTimer");
    int timer = -1;
    while ((timer = FindEntityByClassname(timer, "team_round_timer")) != -1)
    {
        if (IsAotAttackTimer(timer))
        {
            continue;
        }
        bool koth = timer == redKoth && !IsAotBluAttack() && !(IsAotKothWanted() && IsAotWaveRunning());
        bool mapTimer = GetEntProp(timer, Prop_Data, "m_iHammerID") != 0 && GetEntProp(timer, Prop_Send, "m_nState") == AOT_TIMER_NORMAL;
        if (!koth && !mapTimer)
        {
            continue;
        }
        if (GetEntProp(timer, Prop_Send, "m_bIsDisabled") && GetEntProp(timer, Prop_Send, "m_bTimerPaused"))
        {
            continue;
        }
        AcceptEntityInput(timer, "Disable");
        stopped++;
    }
    return stopped;
}

// The defending team may not capture the points the attacking team owns when
// the round starts: RED from BLU's, or BLU from RED's when reversed. With the
// humans attacking as BLU (blu_attack.inc) that keeps RED's robots out of
// BLU's points.
int LockAotRobotPointsFromHumans()
{
    int resource = GetAotObjectiveResource();
    if (resource == -1)
    {
        return 0;
    }
    int robots = GetAotAttackSide();
    int humans = GetAotDefendTeam();
    char input[8];
    FormatEx(input, sizeof(input), "%d 0", humans);
    int locked;
    char pointName[64];
    int area = -1;
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
    {
        FindAotAreaPoint(area, pointName, sizeof(pointName));
        int point = pointName[0] != '\0' ? FindAotEntityByName(pointName, "team_control_point") : -1;
        if (point == -1 || GetEntProp(point, Prop_Data, "m_iDefaultOwner") != robots)
        {
            continue;
        }
        int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
        // The objective resource's arrays are by point and team
        // (TEAM_ARRAY in team_objectiveresource.h).
        if (index < 0 || index >= AOT_MAX_POINTS || !GetEntProp(resource, Prop_Send, "m_bTeamCanCap", _, index + humans * AOT_MAX_POINTS))
        {
            continue;
        }
        SetVariantString(input);
        AcceptEntityInput(area, "SetTeamCanCap");
        RememberAotLockedArea(area, humans);
        locked++;
    }
    return locked;
}

void RememberAotLockedArea(int area, int team)
{
    int ref = AotEntRef(area);
    int free = -1;
    for (int slot = 0; slot < AOT_MAX_LOCKED_AREAS; slot++)
    {
        if (g_AotLockedAreas[slot] == ref && g_AotLockedTeam[slot] == team)
        {
            return;
        }
        if (free == -1 && EntRefToEntIndex(g_AotLockedAreas[slot]) == INVALID_ENT_REFERENCE)
        {
            free = slot;
        }
    }
    if (free != -1)
    {
        g_AotLockedAreas[free] = ref;
        g_AotLockedTeam[free] = team;
    }
}

// The humans changed side (robot_team.inc): the areas AOT locked from their
// old team may be captured by that team again (it is the robots' now), and
// the next ApplyAotMapRules locks the other team's.
void UnlockAotHumanPoints()
{
    char input[8];
    int unlocked;
    for (int slot = 0; slot < AOT_MAX_LOCKED_AREAS; slot++)
    {
        int area = EntRefToEntIndex(g_AotLockedAreas[slot]);
        g_AotLockedAreas[slot] = INVALID_ENT_REFERENCE;
        if (area == INVALID_ENT_REFERENCE)
        {
            continue;
        }
        FormatEx(input, sizeof(input), "%d 1", g_AotLockedTeam[slot]);
        SetVariantString(input);
        AcceptEntityInput(area, "SetTeamCanCap");
        unlocked++;
    }
    if (unlocked > 0)
    {
        AotTrace("aot_points_unlocked", "count=%d", unlocked);
    }
    if (AreAotMapRulesWanted())
    {
        ApplyAotMapRules("side_switch");
    }
}

// Every point back to the owner the map gives it. Not on a payload map (see
// the top of this file). On a later stage of a map (attack_stages.inc) the
// points of the stages before it are the attackers', on every map.
void ResetAotControlPoints(const char[] when)
{
    bool payload = IsAotCartRound();
    if (payload && !HasAotStages())
    {
        return;
    }
    if (HasAotStages() && StrEqual(when, "wave_complete"))
    {
        // The put back does it from the round start (payload_reset.inc), or
        // the round restarts for the next stage.
        return;
    }
    int reset;
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        bool earlier = IsAotEarlierStagePoint(point);
        if (payload && !earlier)
        {
            continue;
        }
        int owner = earlier ? GetAotAttackSide() : GetEntProp(point, Prop_Data, "m_iDefaultOwner");
        if (GetEntProp(point, Prop_Send, "m_iTeamNum") == owner)
        {
            continue;
        }
        g_AotResettingPoints = true;
        SetVariantInt(owner);
        AcceptEntityInput(point, "SetOwner");
        g_AotResettingPoints = false;
        reset++;
    }
    if (reset > 0)
    {
        LogMessage("AOT: %d control points of %s back to their owners at the %s", reset, g_AotMap, StrEqual(when, "wave_complete") ? "end of the wave" : "wave start");
    }
    AotTrace("aot_points_reset", "when=%s count=%d", when, reset);
}

// RED's intel captured in an earlier wave would count towards
// tf_flag_caps_per_round.
void ResetAotFlagCaptures()
{
    int team = -1;
    while ((team = FindEntityByClassname(team, "tf_team")) != -1)
    {
        if (GetEntProp(team, Prop_Send, "m_nFlagCaptures") != 0)
        {
            SetEntProp(team, Prop_Send, "m_nFlagCaptures", 0);
        }
    }
}
