// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_KOTH_CLOCK_INCLUDED
    #endinput
#endif
#define _AOT_KOTH_CLOCK_INCLUDED

// AOT: the hill of a King of the Hill map as the attackers' objective. As in
// the original Attack on Teufort, the attackers must hold the hill for a
// whole clock. tf_logic_koth makes the two team clocks
// with the map's own timer_length (180 seconds on Viaduct). On a normal map
// the hill's capture outputs resume one clock and pause the other, but in
// Mann vs. Machine both clocks are disabled and a disabled clock ignores
// Resume (CTeamRoundTimer::ResumeTimer), so AOT runs the clocks itself:
// both clocks run, each while its team owns the hill in a wave, and are
// paused otherwise, as in a normal match (#74). While anybody is capturing
// the hill, TF2 holds a clock at zero (overtime, CTFGameRules::TimerMayExpire),
// and so does AOT: a wave ends on a clock only once the hill is quiet.
// The attackers' clock run out completes their objective (outcome.inc): the
// robots win the wave, or with the humans attacking as BLU (blu_attack.inc)
// the humans do. The defenders' clock run out wins the wave for the
// defenders: the humans defending win it with robots left, and with the
// humans attacking the robots kept the hill and the wave is lost. Reversed
// (robot_team.inc) the robots are RED, so RED's clock is the attackers'.
// TF2 draws the two clocks behind the wave panel; clock_hud.inc shows them.
// What AOT changes:
//   - the map's own win (a team owning the hill when its clock is out) is off
//     with every control point win (map_rules.inc);
//   - each wave starts like the map's round: the hill belongs to nobody, is
//     locked for the map's unlock_point time, and both clocks are full and
//     paused. A won wave stops the clocks at once, so nothing counts down
//     between waves. A lost wave restarts the round, which makes all of it
//     again.
// Included from aot.sp.

// A King of the Hill map that AOT turned into Mann vs. Machine.
bool IsAotKothWanted()
{
    return AreAotMapRulesWanted() && IsAotKothMap();
}

// Both clocks on, full and paused, and at a wave start the hill locked for the
// map's unlock time (tf_logic_koth's RoundSpawn and RoundActivate).
void ResetAotKothClocks(bool waveStart)
{
    int logic = FindEntityByClassname(-1, "tf_logic_koth");
    if (!IsAotKothWanted() || logic == -1)
    {
        return;
    }
    int length = GetEntProp(logic, Prop_Data, "m_nTimerInitialLength");
    static const char clocks[][] = { "m_hBlueKothTimer", "m_hRedKothTimer" };
    for (int index = 0; index < sizeof(clocks); index++)
    {
        int clock = GameRules_GetPropEnt(clocks[index]);
        if (clock > MaxClients && IsValidEntity(clock))
        {
            // A disabled clock ignores SetTime (SetTimeRemaining), and the
            // defenders' is disabled between waves (map_rules.inc): it kept
            // the last wave's time, so after a wave won on the clock the
            // next one ended as soon as they held the hill.
            SetEntProp(clock, Prop_Send, "m_bIsDisabled", 0);
            SetVariantInt(length);
            AcceptEntityInput(clock, "SetTime");
            AcceptEntityInput(clock, "Pause");
        }
    }
    int unlock = GetEntProp(logic, Prop_Data, "m_nTimeToUnlockPoint");
    if (waveStart && unlock > 0)
    {
        int point = -1;
        while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
        {
            SetVariantInt(unlock);
            AcceptEntityInput(point, "SetLocked");
            SetVariantInt(unlock);
            AcceptEntityInput(point, "SetUnlockTime");
        }
    }
    AotTrace("aot_koth_reset", "when=%s length=%d unlock=%d", waveStart ? "wave_start" : "wave_complete", length, waveStart ? unlock : 0);
}

// Every tick (modes.inc, through map_rules.inc): has a team held the hill for
// its whole clock?
void TickAotKothClock()
{
    // cp_sulfur's script turns the hill's clocks on when its setup ends. The
    // wave has AOT's clock there, and TF2 would show the other two instead.
    if (IsAotClockedAttackMap() && AreAotMapRulesWanted() && GameRules_GetProp("m_bPlayingKoth"))
    {
        GameRules_SetProp("m_bPlayingKoth", 0, _, _, true);
        AotTrace("aot_koth_off", "map=%s", g_AotMap);
    }
    if (!IsAotKothWanted() || !IsAotWaveRunning() || g_AotObjectiveReached)
    {
        return;
    }
    int clock = GetAotKothClock(GetAotAttackSide());
    int point = FindEntityByClassname(-1, "team_control_point");
    if (clock == -1 || point == -1)
    {
        return;
    }
    // The defenders' clock: the robots' while the humans attack as BLU, and
    // otherwise the humans'. Run out, it wins the wave for its team.
    int other = GetAotKothClock(GetAotDefendTeam());
    if (other != -1)
    {
        bool defendersHold = DoesAotTeamHoldEveryHill(GetAotDefendTeam());
        RunAotBluKothClock(other, defendersHold);
        if (defendersHold && GetAotClockLeft(other) <= 0.0 && !IsAotAnyHillBeingCaptured())
        {
            if (IsAotBluAttack())
            {
                LoseAotAttackWave();
            }
            else
            {
                WinAotDefendWave("koth");
            }
            return;
        }
    }
    bool held = DoesAotTeamHoldEveryHill(GetAotAttackSide());
    RunAotBluKothClock(clock, held);
    if (!held || GetAotClockLeft(clock) > 0.0 || IsAotAnyHillBeingCaptured())
    {
        return;
    }
    int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
    int client = index >= 0 && index < AOT_MAX_POINTS ? g_AotPointCapper[index] : -1;
    AotAttackersReachedObjective(IsAotClient(client) ? client : -1, FindAotCaptureArea(point), "koth");
}

// A team's King of the Hill clock, or -1.
int GetAotKothClock(int team)
{
    int clock = GameRules_GetPropEnt(team == view_as<int>(TFTeam_Red) ? "m_hRedKothTimer" : "m_hBlueKothTimer");
    return clock > MaxClients && IsValidEntity(clock) ? clock : -1;
}

// The humans defending held the hill until their clock ran out: they win the
// wave, as RED wins a normal King of the Hill round, with robots still left.
void WinAotDefendWave(const char[] objective)
{
    g_AotObjectiveReached = true;
    char team[8];
    strcopy(team, sizeof(team), GetAotDefendTeam() == view_as<int>(TFTeam_Red) ? "RED" : "BLU");
    LogMessage("AOT: %s's humans held the hill on %s until their clock ran out in wave %d; they win the wave", team, g_AotMap, GetAotWave());
    AotTrace("aot_objective", "objective=%s client=-1 zone=-1 wave=%d result=defenders_win", objective, GetAotWave());
    WinAotAttackWave(objective);
}

// A team's clock runs exactly while it holds the hill. Enable clears the
// disabled flag the clocks have in Mann vs. Machine and resumes the clock.
void RunAotBluKothClock(int clock, bool held)
{
    bool running = !GetEntProp(clock, Prop_Send, "m_bIsDisabled") && !GetEntProp(clock, Prop_Send, "m_bTimerPaused");
    if (held == running)
    {
        return;
    }
    AcceptEntityInput(clock, held ? "Enable" : "Pause");
    AotTrace("aot_koth_clock", "state=%s left=%.1f", held ? "run" : "pause", GetAotClockLeft(clock));
}

// Seconds left on a team_round_timer: a paused clock keeps them, a running one
// counts to its end time.
float GetAotClockLeft(int clock)
{
    if (GetEntProp(clock, Prop_Send, "m_bTimerPaused"))
    {
        return GetEntPropFloat(clock, Prop_Send, "m_flTimeRemaining");
    }
    return GetEntPropFloat(clock, Prop_Send, "m_flTimerEndTime") - GetGameTime();
}

// A map with more than one hill (2koth_abbey) runs a team's clock only while
// it holds all of them (its capture counters), so AOT asks the same. With one
// hill this is that hill.
bool DoesAotTeamHoldEveryHill(int team)
{
    int resource = GetAotObjectiveResource();
    int count = resource == -1 ? 0 : GetEntProp(resource, Prop_Send, "m_iNumControlPoints");
    count = count > AOT_MAX_POINTS ? AOT_MAX_POINTS : count;
    for (int index = 0; index < count; index++)
    {
        if (GetEntProp(resource, Prop_Send, "m_iOwner", _, index) != team)
        {
            return false;
        }
    }
    return count > 0;
}

bool IsAotAnyHillBeingCaptured()
{
    int resource = GetAotObjectiveResource();
    int count = resource == -1 ? 0 : GetEntProp(resource, Prop_Send, "m_iNumControlPoints");
    count = count > AOT_MAX_POINTS ? AOT_MAX_POINTS : count;
    for (int index = 0; index < count; index++)
    {
        if (GetEntProp(resource, Prop_Send, "m_iCappingTeam", _, index) != 0)
        {
            return true;
        }
    }
    return false;
}
