// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_PASS_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_PASS_INCLUDED

// PASS Time (#71): the robots play for the JACK and score it in RED's goal.
// The official mode (Valve's passtime_logic): one ball, the JACK
// (passtime_ball), spawns at the map's info_passtime_ball_spawn. A player who
// touches it carries it with the PASS gun, which throws it or passes it to a
// teammate. Each func_passtime_goal belongs to the team that scores in it, at
// the other team's end: a hoop or tower the JACK is thrown through, or an end
// zone the carrier walks into. A score adds the goal's points to the team's
// flag captures, and tf_passtime_scores_per_round of them win the round.
// Killing the carrier knocks the JACK loose; anyone may then pick it up or
// catch it in the air.
// What AOT does here, with the robots attacking:
//   - the marker (objective.inc) goes on the loose JACK, so the robots go and
//     pick it up by touch; on a human who carries it, so they hunt the
//     carrier; and while a robot carries it, on the robots' goal: the nearest
//     open end zone of theirs (the carrier walks in and scores), else the
//     nearest open hoop or tower;
//   - the carrier throws the JACK through a hoop or tower of its team when one
//     is in range with a clear arc, and passes it to a robot nearer the goal
//     when it is badly hurt (goal_pass_throw.inc);
//   - the attackers' score reaching the win score is the attackers' objective
//     (AotAttackersReachedObjective, "pass"): the wave is lost. It is checked
//     on each score, before TF2 counts it, so AOT ends the round, not the
//     map's own win. Every wave starts from zero, and the defenders' score
//     stays at zero: RED never wins a round in Mann vs. Machine
//     (map_rules.inc). Scores between waves count for nobody.
// With the humans attacking as BLU (blu_attack.inc) their score reaching the
// win score wins them the wave; the robots go for the JACK and its carrier to
// stop them, and a robot that has it keeps it.
// Owned by the PASS Time helper. Called from mode_goals.inc only on this mode.
// Included from aot.sp, after outcome.inc.

#define AOT_PASS_LOGIC "passtime_logic"
// The objective's name for outcome.inc.
#define AOT_PASS_OBJECTIVE "pass"
// func_passtime_goal's m_iGoalType (CFuncPasstimeGoal::GoalType in the SDK):
// an end zone is one a carrier scores in by walking in.
#define AOT_PASS_GOAL_ENDZONE 1
// EF_NODRAW: the JACK is out of play while it waits to spawn again.
#define AOT_PASS_EF_NODRAW 32

#include "goal_pass_throw.inc"

ConVar g_CvarAotPassScores;
bool g_AotPassEventsHooked;
// A wave ran at the last tick: the next wave start sets the scores to zero.
bool g_AotPassWaveRan;
int g_AotPassTracedScore = -1;
float g_NextAotPassTraceAt;
// What the robots' goal was last put on: "jack", "carrier", "goal", or ""
// (the usual goal, a RED player).
char g_AotPassGoalWhat[8];

// ---- The logic, the JACK and the scores ---------------------------------------------

int FindAotPassLogic()
{
    return FindEntityByClassname(-1, AOT_PASS_LOGIC);
}

// The JACK, or -1 before it first spawns.
int GetAotPassBall(int logic)
{
    if (logic == -1 || !HasEntProp(logic, Prop_Send, "m_hBall"))
    {
        return -1;
    }
    int ball = GetEntPropEnt(logic, Prop_Send, "m_hBall");
    return ball > MaxClients && IsValidEntity(ball) ? ball : -1;
}

// The player carrying the JACK, or -1.
int GetAotPassCarrier(int ball)
{
    int carrier = ball != -1 && HasEntProp(ball, Prop_Send, "m_hCarrier") ? GetEntPropEnt(ball, Prop_Send, "m_hCarrier") : -1;
    return IsAotClient(carrier) && IsPlayerAlive(carrier) ? carrier : -1;
}

bool IsAotPassBallInPlay(int ball)
{
    return (GetEntProp(ball, Prop_Send, "m_fEffects") & AOT_PASS_EF_NODRAW) == 0;
}

// A team's score: its flag captures, as on TF2's PASS Time HUD.
int GetAotPassScore(int team)
{
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "tf_team")) != -1)
    {
        if (GetEntProp(entity, Prop_Send, "m_iTeamNum") == team)
        {
            return GetEntProp(entity, Prop_Send, "m_nFlagCaptures");
        }
    }
    return 0;
}

void SetAotPassScore(int team, int score)
{
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "tf_team")) != -1)
    {
        if (GetEntProp(entity, Prop_Send, "m_iTeamNum") == team && GetEntProp(entity, Prop_Send, "m_nFlagCaptures") != score)
        {
            SetEntProp(entity, Prop_Send, "m_nFlagCaptures", score);
        }
    }
}

// The win score; 0 or less plays on forever, as in TF2.
int GetAotPassWinScore()
{
    if (g_CvarAotPassScores == null)
    {
        g_CvarAotPassScores = FindConVar("tf_passtime_scores_per_round");
    }
    return g_CvarAotPassScores != null ? g_CvarAotPassScores.IntValue : 0;
}

// ---- Goals -------------------------------------------------------------------------

// A goal the team scores in right now: its own, switched on, worth points
// (-1 points is a map's kill zone for the JACK).
bool IsAotPassGoalOpen(int goal, int team)
{
    return GetEntProp(goal, Prop_Send, "m_iTeamNum") == team && !GetEntProp(goal, Prop_Data, "m_bDisabled")
        && GetEntProp(goal, Prop_Data, "m_iPoints") > 0;
}

bool IsAotPassEndZone(int goal)
{
    return GetEntProp(goal, Prop_Send, "m_iGoalType") == AOT_PASS_GOAL_ENDZONE;
}

// The goal a carrier of the team at from heads for: the nearest open end zone,
// else the nearest open hoop or tower. Its middle goes in center; -1 if none.
int FindAotPassScoreGoal(int team, const float from[3], float center[3])
{
    int best = -1;
    bool bestZone;
    float bestGap;
    float middle[3];
    int goal = -1;
    while ((goal = FindEntityByClassname(goal, "func_passtime_goal")) != -1)
    {
        if (!IsAotPassGoalOpen(goal, team))
        {
            continue;
        }
        bool zone = IsAotPassEndZone(goal);
        GetAotEntityCenter(goal, middle);
        float gap = GetVectorDistance(from, middle);
        if (best == -1 || (zone && !bestZone) || (zone == bestZone && gap < bestGap))
        {
            best = goal;
            bestZone = zone;
            bestGap = gap;
            center[0] = middle[0];
            center[1] = middle[1];
            center[2] = middle[2];
        }
    }
    return best;
}

// ---- The goal ----------------------------------------------------------------------

// Where the robots' marker goes on this mode and what it is. False hands the
// robots back to the usual goal (robot_goal.inc): a RED player.
bool FindAotPassGoal(float origin[3], char[] kind, int maxlen)
{
    int ball = GetAotPassBall(FindAotPassLogic());
    if (ball == -1)
    {
        SetAotPassGoalWhat("");
        return false;
    }
    int carrier = GetAotPassCarrier(ball);
    if (carrier == -1)
    {
        GetEntPropVector(ball, Prop_Data, "m_vecAbsOrigin", origin);
        origin[2] += 16.0;
        DropAotGoalToGround(origin);
        strcopy(kind, maxlen, "jack");
    }
    else if (GetClientTeam(carrier) != GetAotRobotTeam())
    {
        GetClientAbsOrigin(carrier, origin);
        origin[2] += 36.0;
        strcopy(kind, maxlen, "carrier");
    }
    else
    {
        float from[3];
        GetClientAbsOrigin(carrier, from);
        if (IsAotBluAttack() || FindAotPassScoreGoal(GetClientTeam(carrier), from, origin) == -1)
        {
            SetAotPassGoalWhat("");
            return false;
        }
        DropAotGoalToGround(origin);
        strcopy(kind, maxlen, "goal");
    }
    SetAotPassGoalWhat(kind);
    return true;
}

void SetAotPassGoalWhat(const char[] what)
{
    if (!StrEqual(what, g_AotPassGoalWhat))
    {
        strcopy(g_AotPassGoalWhat, sizeof(g_AotPassGoalWhat), what);
        AotTrace("aot_pass_goal", "goal=%s carrier=%d", what[0] != '\0' ? what : "player", g_AotPassCarrier);
    }
}

// ---- Scores ------------------------------------------------------------------------

void HookAotPassEvents()
{
    if (g_AotPassEventsHooked)
    {
        return;
    }
    g_AotPassEventsHooked = true;
    if (!HookEventEx("pass_score", OnAotPassScore) || !HookEventEx("pass_get", OnAotPassHolder) || !HookEventEx("pass_free", OnAotPassHolder))
    {
        LogError("AOT: this game has no PASS Time events; the robots' PASS Time scores are only checked every %.1f s", AOT_TICK);
    }
}

// A score, before TF2 adds it to the team: the attackers' win is AOT's to
// call, and any other score is taken back on the next frame.
public void OnAotPassScore(Event event, const char[] name, bool dontBroadcast)
{
    if (!g_AotRuntime || GetAotMapMode() != AOT_MAPMODE_PASSTIME || !IsAotMvmGame())
    {
        return;
    }
    int client = event.GetInt("scorer");
    int points = event.GetInt("points");
    int team = IsAotClient(client) ? GetClientTeam(client) : 0;
    bool counts = team == GetAotAttackSide() && IsAotWaveRunning();
    int score = GetAotPassScore(team) + points;
    AotTrace("aot_pass_score", "client=%d team=%d robot=%d points=%d score=%d max=%d counts=%d", client, team, IsAotRobot(client), points, score,
        GetAotPassWinScore(), counts);
    if (!counts)
    {
        RequestFrame(Frame_AotPassVoidScores);
        return;
    }
    g_AotPassTracedScore = score;
    CheckAotPassWin(IsAotClient(client) ? client : -1, score);
}

public void Frame_AotPassVoidScores()
{
    if (!g_AotRuntime || GetAotMapMode() != AOT_MAPMODE_PASSTIME || !IsAotMvmGame())
    {
        return;
    }
    SetAotPassScore(GetAotDefendTeam(), 0);
    if (!IsAotWaveRunning())
    {
        SetAotPassScore(GetAotAttackSide(), 0);
    }
}

// The JACK changed hands: picked up, caught, knocked loose.
public void OnAotPassHolder(Event event, const char[] name, bool dontBroadcast)
{
    if (!g_AotRuntime || GetAotMapMode() != AOT_MAPMODE_PASSTIME)
    {
        return;
    }
    KeepAotPassCarrier();
    if (StrEqual(name, "pass_free"))
    {
        int owner = event.GetInt("owner");
        int attacker = event.GetInt("attacker");
        AotTrace("aot_pass_free", "owner=%d robot=%d attacker=%d team=%d", owner, IsAotRobot(owner), attacker, IsAotClient(attacker) ? GetClientTeam(attacker) : -1);
    }
}

void CheckAotPassWin(int client, int score)
{
    int win = GetAotPassWinScore();
    if (win <= 0 || score < win || g_AotObjectiveReached)
    {
        return;
    }
    LogMessage("AOT: %s scored %d of %d PASS Time goals on %s in wave %d", GetAotAttackSide() == view_as<int>(TFTeam_Red) ? "RED" : "BLU", score, win, g_AotMap,
        GetAotWave());
    AotAttackersReachedObjective(client, -1, AOT_PASS_OBJECTIVE);
}

// ---- The tick ----------------------------------------------------------------------

// Every AOT tick (0.5 s) while this mode's map runs: scores, wave loss, the
// carrier the throws are for.
void TickAotPass()
{
    if (!g_AotRuntime || !IsAotMvmGame() || FindAotPassLogic() == -1)
    {
        return;
    }
    HookAotPassEvents();
    KeepAotPassCarrier();
    // The defenders' points never count: their win would only lose the wave.
    SetAotPassScore(GetAotDefendTeam(), 0);
    bool running = IsAotWaveRunning();
    if (running && !g_AotPassWaveRan)
    {
        StartAotPassWave();
    }
    g_AotPassWaveRan = running;
    int side = GetAotAttackSide();
    if (!running)
    {
        SetAotPassScore(side, 0);
        return;
    }
    int score = GetAotPassScore(side);
    TraceAotPass(score);
    CheckAotPassWin(-1, score);
}

// A wave starts: the attackers' score from zero, as the round's own start has it.
void StartAotPassWave()
{
    int side = GetAotAttackSide();
    int had = GetAotPassScore(side);
    SetAotPassScore(side, 0);
    g_AotPassTracedScore = -1;
    int goals;
    int zones;
    int goal = -1;
    while ((goal = FindEntityByClassname(goal, "func_passtime_goal")) != -1)
    {
        if (IsAotPassGoalOpen(goal, side))
        {
            goals++;
            zones += IsAotPassEndZone(goal) ? 1 : 0;
        }
    }
    AotTrace("aot_pass_wave", "wave=%d had=%d max=%d open_goals=%d end_zones=%d ball=%d", GetAotWave(), had, GetAotPassWinScore(), goals, zones,
        GetAotPassBall(FindAotPassLogic()));
}

// For a test: the score as it changes, and the state every 5 s.
void TraceAotPass(int score)
{
    bool due = AotDue(g_NextAotPassTraceAt, 5.0);
    if (score == g_AotPassTracedScore && !due)
    {
        return;
    }
    g_AotPassTracedScore = score;
    int ball = GetAotPassBall(FindAotPassLogic());
    int carrier = GetAotPassCarrier(ball);
    float origin[3];
    if (ball != -1)
    {
        GetEntPropVector(ball, Prop_Data, "m_vecAbsOrigin", origin);
    }
    AotTrace("aot_pass", "wave=%d score=%d max=%d ball=%s at=%.0f,%.0f,%.0f carrier=%d team=%d robot=%d goal=%s", GetAotWave(), score, GetAotPassWinScore(),
        ball == -1 ? "none" : (carrier != -1 ? "held" : (IsAotPassBallInPlay(ball) ? "free" : "out")), origin[0], origin[1], origin[2], carrier,
        carrier != -1 ? GetClientTeam(carrier) : -1, IsAotRobot(carrier), g_AotPassGoalWhat[0] != '\0' ? g_AotPassGoalWhat : "player");
}

// Map end: forget everything this mode kept.
void ResetAotPass()
{
    g_AotPassWaveRan = false;
    g_AotPassTracedScore = -1;
    g_NextAotPassTraceAt = 0.0;
    g_AotPassGoalWhat[0] = '\0';
    ResetAotPassThrow();
}
