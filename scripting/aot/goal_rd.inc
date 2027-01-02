// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_RD_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_RD_INCLUDED

// Robot Destruction (#71): the robots play the map's own objective. On an rd_
// map each team has robots of the map's (tf_robot_destruction_robot) that
// spill reactor cores (item_bonuspack) as they are hurt and destroyed; a team
// scores by picking those cores up, and the map's logic
// (tf_logic_robot_destruction) holds both scores and the points that win.
// What AOT does here, with the robots attacking:
//   - the marker (objective.inc) goes on the nearest core lying on the map,
//     so the robots pick it up, else on the defenders' robot the robots go
//     for: one that is not shielded (a group of the map's robots stays
//     shielded until the one before it falls), kept until it falls;
//   - in Mann vs. Machine no invader may take any pack (CTFPowerup::
//     ValidTouch), so BLU could never pick a core up. For the one touch of a
//     BLU player AOT switches the game's Mann vs. Machine flag off, as for a
//     health kit (blu_pickups.inc). Only with aot_pd_rd_scoring 1;
//   - the attackers' score (BLU's, RED's when reversed) is the objective: when
//     it reaches the map's win score in a wave, the wave is lost
//     (AotAttackersReachedObjective, "cores"). Each wave starts at zero;
//   - the defenders' score is kept at zero: RED never wins a round in Mann vs.
//     Machine (every round end loses the wave, map_rules.inc), so the map's
//     own win for them is never reached.
// With the humans attacking as BLU (blu_attack.inc) the cores are theirs to
// collect: their score reaching the win score wins them the wave, and the
// robots keep the usual goal.
// Owned by the Robot Destruction helper. Called from mode_goals.inc only on
// this mode. Included from aot.sp, after outcome.inc.

#define AOT_RD_LOGIC "tf_logic_robot_destruction"
#define AOT_RD_ROBOT "tf_robot_destruction_robot"
#define AOT_RD_CORE "item_bonuspack"
// The robots go for a core this close to one of them; one farther off waits
// until they are nearer (a core on the far side of the map would pull them
// away from the robot they are breaking).
#define AOT_RD_CORE_RANGE 1600.0
// The objective's name for outcome.inc and the marker's kind.
#define AOT_RD_KIND "cores"

// The defenders' robot the robots go for, as an entity reference.
int g_AotRdTarget = INVALID_ENT_REFERENCE;
// A wave ran at the last tick: the next wave start sets the scores to zero.
bool g_AotRdWaveRan;
// The attackers' score at the last trace, and when the next trace is due.
int g_AotRdTracedScore = -1;
float g_NextAotRdTraceAt;
// What the robots' goal was last put on: "core" or "robot".
char g_AotRdGoalWhat[8];

// 1: the banking of goal_pd_zone.inc and BLU's touch of a core (#71).
ConVar g_CvarAotPdRdScoring;
// The core whose touch runs with Mann vs. Machine off right now.
int g_AotRdTouched = INVALID_ENT_REFERENCE;

int FindAotRdLogic()
{
    return FindEntityByClassname(-1, AOT_RD_LOGIC);
}

// ---- Scores -----------------------------------------------------------------------

// A team's score: the one on the HUD, or the one it is counting up to when
// that is higher (the logic adds picked-up points to the HUD over time).
int GetAotRdScore(int logic, int team)
{
    bool red = team == view_as<int>(TFTeam_Red);
    int score = GetAotRdLogicInt(logic, red ? "m_nRedScore" : "m_nBlueScore");
    int target = GetAotRdLogicInt(logic, red ? "m_nRedTargetPoints" : "m_nBlueTargetPoints");
    return target > score ? target : score;
}

void SetAotRdScore(int logic, int team, int score)
{
    bool red = team == view_as<int>(TFTeam_Red);
    SetAotRdLogicInt(logic, red ? "m_nRedScore" : "m_nBlueScore", score);
    SetAotRdLogicInt(logic, red ? "m_nRedTargetPoints" : "m_nBlueTargetPoints", score);
}

// The score that wins the map's round; 0 when the logic has none.
int GetAotRdMaxScore(int logic)
{
    return GetAotRdLogicInt(logic, "m_nMaxPoints");
}

int GetAotRdLogicInt(int logic, const char[] prop)
{
    return HasEntProp(logic, Prop_Send, prop) ? GetEntProp(logic, Prop_Send, prop) : 0;
}

void SetAotRdLogicInt(int logic, const char[] prop, int value)
{
    if (HasEntProp(logic, Prop_Send, prop) && GetEntProp(logic, Prop_Send, prop) != value)
    {
        SetEntProp(logic, Prop_Send, prop, value);
    }
}

// ---- The map's robots and their cores -------------------------------------------

// A robot of the map's that is still standing.
bool IsAotRdRobotUp(int robot)
{
    return IsValidEntity(robot) && GetEntProp(robot, Prop_Data, "m_iHealth") > 0;
}

// Its group is not open to attack yet: nothing hurts it. TF2 sends no property
// for the shield (m_bShielded is the server's own), but gives a shielded robot
// skin 2 (RED) or 3 (BLU) and an open one 0 or 1 (#184).
bool IsAotRdRobotShielded(int robot)
{
    return GetEntProp(robot, Prop_Send, "m_nSkin") >= 2;
}

// How far the nearest living robot (a mission bot) is from a place; -1.0 when
// none is alive.
float GetAotRdRobotGap(const float place[3])
{
    float nearest = -1.0;
    float origin[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || !IsAotRobot(client))
        {
            continue;
        }
        GetClientAbsOrigin(client, origin);
        float gap = GetVectorDistance(origin, place);
        if (nearest < 0.0 || gap < nearest)
        {
            nearest = gap;
        }
    }
    return nearest;
}

// The core lying on the map nearest to a robot, within AOT_RD_CORE_RANGE of
// one, or -1.
int FindAotRdCore(float origin[3])
{
    int best = -1;
    float bestGap = -1.0;
    float place[3];
    int core = -1;
    while ((core = FindEntityByClassname(core, AOT_RD_CORE)) != -1)
    {
        if (!IsAotRdCoreFree(core))
        {
            continue;
        }
        GetEntPropVector(core, Prop_Data, "m_vecAbsOrigin", place);
        float gap = GetAotRdRobotGap(place);
        if (gap >= 0.0 && gap <= AOT_RD_CORE_RANGE && (bestGap < 0.0 || gap < bestGap))
        {
            best = core;
            bestGap = gap;
            origin = place;
        }
    }
    return best;
}

// A core the robots can take: not switched off, not hidden, and not one
// only the defenders may pick up.
bool IsAotRdCoreFree(int core)
{
    if (HasEntProp(core, Prop_Data, "m_bDisabled") && GetEntProp(core, Prop_Data, "m_bDisabled"))
    {
        return false;
    }
    if (GetEntProp(core, Prop_Send, "m_fEffects") & 32)
    {
        // EF_NODRAW: taken and waiting to respawn, or not out yet.
        return false;
    }
    return GetEntProp(core, Prop_Send, "m_iTeamNum") != GetAotDefendTeam();
}

// The defenders' robot the robots go for: the one they went for while it
// stands and is open to attack, else the open one nearest to a robot, else a
// shielded one (its shield drops when the group before it falls). -1 when
// the defenders have none standing.
int FindAotRdTarget()
{
    int kept = EntRefToEntIndex(g_AotRdTarget);
    if (kept != INVALID_ENT_REFERENCE && IsAotRdRobotUp(kept) && !IsAotRdRobotShielded(kept)
        && GetEntProp(kept, Prop_Send, "m_iTeamNum") == GetAotDefendTeam())
    {
        return kept;
    }
    int open = -1;
    int shielded = -1;
    float openGap = -1.0;
    float shieldedGap = -1.0;
    float place[3];
    int robot = -1;
    while ((robot = FindEntityByClassname(robot, AOT_RD_ROBOT)) != -1)
    {
        if (GetEntProp(robot, Prop_Send, "m_iTeamNum") != GetAotDefendTeam() || !IsAotRdRobotUp(robot))
        {
            continue;
        }
        GetEntPropVector(robot, Prop_Data, "m_vecAbsOrigin", place);
        // With no robot alive to measure from, any will do.
        float gap = GetAotRdRobotGap(place);
        if (IsAotRdRobotShielded(robot))
        {
            if (shielded == -1 || gap < shieldedGap)
            {
                shielded = robot;
                shieldedGap = gap;
            }
        }
        else if (open == -1 || gap < openGap)
        {
            open = robot;
            openGap = gap;
        }
    }
    g_AotRdTarget = open != -1 ? AotEntRef(open) : INVALID_ENT_REFERENCE;
    return open != -1 ? open : shielded;
}

// ---- Picking a core up -----------------------------------------------------------

// Every core as it is made (modes.inc).
void HandleAotRdEntity(int entity, const char[] classname)
{
    if (StrEqual(classname, AOT_RD_CORE))
    {
        SDKHook(entity, SDKHook_Touch, OnAotRdCoreTouch);
        SDKHook(entity, SDKHook_TouchPost, OnAotRdCoreTouchPost);
    }
}

public Action OnAotRdCoreTouch(int core, int other)
{
    if (UseAotPdScoring() && IsAotClient(other) && g_AotRdTouched == INVALID_ENT_REFERENCE && g_AotRuntime && IsAotMvmGame()
        && GetClientTeam(other) == view_as<int>(TFTeam_Blue) && GetAotAttackSide() == view_as<int>(TFTeam_Blue))
    {
        g_AotRdTouched = AotEntRef(core);
        GameRules_SetProp("m_bPlayingMannVsMachine", 0);
        RequestFrame(Frame_AotRdCoreTouch);
    }
    return Plugin_Continue;
}

public void OnAotRdCoreTouchPost(int core, int other)
{
    EndAotRdTouch();
}

// A core that was taken is gone within the touch (OnEntityDestroyed, aot.sp),
// and then the touch may have no post hook.
void OnAotRdCoreDestroyed(int entity)
{
    if (g_AotRdTouched != INVALID_ENT_REFERENCE && EntRefToEntIndex(g_AotRdTouched) == entity)
    {
        EndAotRdTouch();
    }
}

// The flag is never left off past the frame.
public void Frame_AotRdCoreTouch()
{
    EndAotRdTouch();
}

void EndAotRdTouch()
{
    if (g_AotRdTouched != INVALID_ENT_REFERENCE)
    {
        g_AotRdTouched = INVALID_ENT_REFERENCE;
        GameRules_SetProp("m_bPlayingMannVsMachine", 1);
    }
}

// ---- The goal ---------------------------------------------------------------------

// Where the robots' marker goes on this mode and what it is. False hands the
// robots back to the usual goal (robot_goal.inc).
bool FindAotRdGoal(float origin[3], char[] kind, int maxlen)
{
    if (IsAotBluAttack() || FindAotRdLogic() == -1)
    {
        return false;
    }
    char what[8];
    if (FindAotRdCore(origin) != -1)
    {
        strcopy(what, sizeof(what), "core");
    }
    else
    {
        int robot = FindAotRdTarget();
        if (robot == -1)
        {
            return false;
        }
        GetEntPropVector(robot, Prop_Data, "m_vecAbsOrigin", origin);
        strcopy(what, sizeof(what), "robot");
    }
    DropAotGoalToGround(origin);
    if (!StrEqual(what, g_AotRdGoalWhat))
    {
        strcopy(g_AotRdGoalWhat, sizeof(g_AotRdGoalWhat), what);
        AotTrace("aot_rd_goal", "what=%s x=%.0f y=%.0f z=%.0f", what, origin[0], origin[1], origin[2]);
    }
    // One kind for both: the marker's log line (objective.inc) is written
    // once, not at every core the robots run to.
    strcopy(kind, maxlen, AOT_RD_KIND);
    return true;
}

// ---- The tick ---------------------------------------------------------------------

// Every AOT tick (0.5 s) while this mode's map runs: objective state, wave loss.
void TickAotRd()
{
    if (!IsAotMvmGame())
    {
        return;
    }
    int logic = FindAotRdLogic();
    if (logic == -1)
    {
        return;
    }
    // The defenders' cores never count: their win would only lose the wave.
    SetAotRdScore(logic, GetAotDefendTeam(), 0);
    if (g_AotRuntime)
    {
        // Reads aot_pd_rd_scoring for the whole map, once the configs have run.
        UseAotPdScoring();
    }
    bool running = IsAotWaveRunning();
    if (running && !g_AotRdWaveRan)
    {
        StartAotRdWave(logic);
    }
    g_AotRdWaveRan = running;
    if (!running)
    {
        // Cores picked up between waves do not count.
        SetAotRdScore(logic, GetAotAttackSide(), 0);
        return;
    }
    int side = GetAotAttackSide();
    int score = GetAotRdScore(logic, side);
    int win = GetAotRdMaxScore(logic);
    TraceAotRd(score, win);
    if (win <= 0 || score < win || g_AotObjectiveReached)
    {
        return;
    }
    LogMessage("AOT: %s reached %d of %d reactor core points on %s in wave %d", side == view_as<int>(TFTeam_Red) ? "RED" : "BLU", score, win, g_AotMap, GetAotWave());
    AotAttackersReachedObjective(-1, -1, AOT_RD_KIND);
}

// A wave starts: both scores from zero, as the round's own start has them.
void StartAotRdWave(int logic)
{
    int side = GetAotAttackSide();
    int had = GetAotRdScore(logic, side);
    SetAotRdScore(logic, side, 0);
    g_AotRdTarget = INVALID_ENT_REFERENCE;
    g_AotRdTracedScore = -1;
    AotTrace("aot_rd_wave", "wave=%d had=%d max=%d", GetAotWave(), had, GetAotRdMaxScore(logic));
}

// For a test: the score as it changes, and the map's robots every 5 s.
void TraceAotRd(int score, int win)
{
    bool due = AotDue(g_NextAotRdTraceAt, 5.0);
    if (score == g_AotRdTracedScore && !due)
    {
        return;
    }
    g_AotRdTracedScore = score;
    int open;
    int shielded;
    int robot = -1;
    while ((robot = FindEntityByClassname(robot, AOT_RD_ROBOT)) != -1)
    {
        if (GetEntProp(robot, Prop_Send, "m_iTeamNum") != GetAotDefendTeam() || !IsAotRdRobotUp(robot))
        {
            continue;
        }
        if (IsAotRdRobotShielded(robot))
        {
            shielded++;
        }
        else
        {
            open++;
        }
    }
    int cores;
    int core = -1;
    while ((core = FindEntityByClassname(core, AOT_RD_CORE)) != -1)
    {
        cores++;
    }
    AotTrace("aot_rd", "wave=%d score=%d max=%d open=%d shielded=%d cores=%d goal=%s", GetAotWave(), score, win, open, shielded, cores, g_AotRdGoalWhat);
}

// Map end: forget everything this mode kept.
void ResetAotRd()
{
    g_AotRdTouched = INVALID_ENT_REFERENCE;
    g_AotRdTarget = INVALID_ENT_REFERENCE;
    g_AotRdWaveRan = false;
    g_AotRdTracedScore = -1;
    g_NextAotRdTraceAt = 0.0;
    g_AotRdGoalWhat[0] = '\0';
}
