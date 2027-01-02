// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ROBOT_SPREAD_INCLUDED
    #endinput
#endif
#define _AOT_ROBOT_SPREAD_INCLUDED

// AOT: the robots split up over every control point they can take at once
// (cp_steel, cp_degroot_keep, the two hills of 2koth_abbey), not all of them
// on the first one. Each robot follows one marker (objective.inc), and TF2
// gives a robot that spawns the marker with the fewest robots following it
// (CTFBot::GetFlagToFetch in Mann vs. Machine), the nearest one on a tie. So
// AOT puts markers on every open point: two each, and one more on the point
// the robots are closest to taking (the most capture progress, fewer RED
// players near it). The main marker is on that point. A robot keeps its marker
// for life, so when a point locks, unlocks or falls, AOT moves whole markers
// to the points that want more, and the robots following one re-route with it.
// With one open point there is only the main marker, as before. On a King of
// the Hill map with more than one hill, a hill the robots hold keeps one
// marker, so some of them stay on it. The robots' way to each point is walked
// as it is for the main marker (robot_reach.inc), and a marker they cannot walk
// to goes to the nearest ground they can: every robot that followed one on the
// second hill of 2koth_abbey stood in its spawn room (#15,
// robot_spread_reach.inc). On a control point map with AOT's control point
// rules (cp_rules.inc), one marker more each on the points a few robots keep
// while the others attack: attacking, the humans' next point when the robots
// own it (a squad holds it); defending (humans attack as BLU), a point the
// robots may take back. Included from aot.sp, after robot_goal.inc.

#define AOT_SPREAD_MAX 12
// How much better another point must be before the extra marker moves there.
#define AOT_SPREAD_SWITCH 0.25
// RED players this close to a point count as its defenders.
#define AOT_SPREAD_GUARD_RANGE 768.0

int g_AotSpreadFlag[AOT_SPREAD_MAX] = {INVALID_ENT_REFERENCE, ...};
int g_AotSpreadPoint[AOT_SPREAD_MAX] = {-1, ...};
// Markers wanted on each point, the main one included; how many points are
// open (under 2: no spread) and the point with the extra marker.
int g_AotSpreadWant[AOT_MAX_POINTS];
int g_AotSpreadOpen;
int g_AotSpreadPriority = -1;
char g_AotSpreadPlan[96];
// The points whose markers stand on the nearest ground the robots can reach,
// and where; when each point's way is walked again.
bool g_AotSpreadMoved[AOT_MAX_POINTS];
float g_AotSpreadMovedTo[AOT_MAX_POINTS][3];
float g_NextAotSpreadReachAt[AOT_MAX_POINTS];
// The marker whose way is walked now (-1: none), its point and place.
int g_AotSpreadWalkSlot = -1;
int g_AotSpreadWalkPoint;
float g_AotSpreadWalkAt[3];

int GetAotSpreadFlag(int slot)
{
    int entity = EntRefToEntIndex(g_AotSpreadFlag[slot]);
    if (entity == INVALID_ENT_REFERENCE || !IsValidEntity(entity))
    {
        g_AotSpreadFlag[slot] = INVALID_ENT_REFERENCE;
        return -1;
    }
    return entity;
}

// AOT's main marker or one of the spread ones.
bool IsAotMarkerFlag(int flag)
{
    if (flag == -1)
    {
        return false;
    }
    if (flag == GetAotMarker())
    {
        return true;
    }
    for (int slot = 0; slot < AOT_SPREAD_MAX; slot++)
    {
        if (GetAotSpreadFlag(slot) == flag)
        {
            return true;
        }
    }
    return false;
}

// A point the robots go for now: unlocked, and theirs to take (on a hill map,
// one they may capture, held or not).
bool IsAotSpreadPointOpen(int resource, int index, bool koth)
{
    if (IsAotPointMapLocked(resource, index))
    {
        return false;
    }
    if (koth)
    {
        return GetAotPointArray(resource, "m_bTeamCanCap", index + GetAotAttackSide() * AOT_MAX_POINTS) != 0;
    }
    if (!CanAotBluTakePoint(resource, index))
    {
        return false;
    }
    // cp_sulfur's last point says it needs no other one first, but it is out of
    // reach until the three before it are taken.
    bool last = IsAotClockedAttackMap() && index == GetAotGoalPointIndex();
    for (int before = 0; last && before < index; before++)
    {
        last = !CanAotBluTakePoint(resource, before);
        if (!last)
        {
            return false;
        }
    }
    return true;
}

// How far the robots' side is with capturing it: 0 to 1.
float GetAotSpreadProgress(int resource, int index)
{
    if (GetEntProp(resource, Prop_Send, "m_iCappingTeam", _, index) != GetAotAttackSide())
    {
        return 0.0;
    }
    // The share of the capture time still left (CTriggerAreaCapture::SetCapTimeRemaining).
    float left = GetEntPropFloat(resource, Prop_Data, "m_flCapPercentages", index);
    return left < 0.0 ? 1.0 : (left > 1.0 ? 0.0 : 1.0 - left);
}

// The players the robots fight (RED's humans; BLU's when they attack) near it.
int CountAotSpreadHumans(int index)
{
    float origin[3];
    if (!GetAotPointGoalOrigin(index, origin))
    {
        return 0;
    }
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || !IsPlayerAlive(client) || GetClientTeam(client) != GetAotTargetTeam())
        {
            continue;
        }
        float at[3];
        GetClientAbsOrigin(client, at);
        count += GetVectorDistance(at, origin) < AOT_SPREAD_GUARD_RANGE ? 1 : 0;
    }
    return count;
}

bool IsAotPointRobots(int resource, int index)
{
    return GetAotPointArray(resource, "m_iOwner", index) == GetAotRobotTeam();
}

// Attacking, the robots favour the point they are taking and the one with
// fewer humans; defending (humans attack as BLU), the one the humans are
// taking and where they are.
float ScoreAotSpreadPoint(int resource, int index, bool koth)
{
    if (koth && IsAotPointRobots(resource, index))
    {
        // A hill they hold: nothing to take there.
        return -1.0;
    }
    float humans = 0.1 * CountAotSpreadHumans(index);
    return GetAotSpreadProgress(resource, index) + (IsAotBluAttack() ? humans : -humans);
}

int PickAotSpreadPriority(int resource, const int[] open, int count, bool koth)
{
    int best = -1;
    float bestScore;
    float keptScore = -100.0;
    for (int row = 0; row < count; row++)
    {
        float score = ScoreAotSpreadPoint(resource, open[row], koth);
        if (best == -1 || score > bestScore)
        {
            best = open[row];
            bestScore = score;
        }
        if (open[row] == g_AotSpreadPriority)
        {
            keptScore = score;
        }
    }
    // The extra marker stays put unless another point is clearly better.
    return keptScore > -100.0 && bestScore < keptScore + AOT_SPREAD_SWITCH ? g_AotSpreadPriority : best;
}

// Every second, from FindAotRobotGoal (robot_goal.inc): the point the main
// marker goes to, or -1 when fewer than two points are open (no spread).
int PlanAotSpread()
{
    int resource = GetAotObjectiveResource();
    int count = resource == -1 ? 0 : GetEntProp(resource, Prop_Send, "m_iNumControlPoints");
    count = count > AOT_MAX_POINTS ? AOT_MAX_POINTS : count;
    bool koth = IsAotKothMap();
    int open[AOT_MAX_POINTS];
    int found;
    for (int index = 0; index < count; index++)
    {
        if (IsAotSpreadPointOpen(resource, index, koth))
        {
            open[found++] = index;
        }
    }
    int holds = found > 0 && !koth ? CollectAotSpreadHolds(resource, count, open, found) : 0;
    if (found + holds < 2)
    {
        StopAotSpread();
        return -1;
    }
    int priority = PickAotSpreadPriority(resource, open, found, koth);
    int total;
    for (int index = 0; index < AOT_MAX_POINTS; index++)
    {
        g_AotSpreadWant[index] = 0;
    }
    for (int row = 0; row < found + holds; row++)
    {
        int index = open[row];
        g_AotSpreadWant[index] = row >= found || (koth && IsAotPointRobots(resource, index)) ? 1 : 2;
        g_AotSpreadWant[index] += index == priority ? 1 : 0;
        total += g_AotSpreadWant[index];
    }
    if (total > AOT_SPREAD_MAX + 1)
    {
        for (int row = 0; row < found + holds; row++)
        {
            g_AotSpreadWant[open[row]] = open[row] == priority ? 2 : 1;
        }
    }
    g_AotSpreadOpen = found + holds;
    g_AotSpreadPriority = priority;
    LogAotSpreadPlan(open, found, holds);
    return priority;
}

// The points a few robots keep (see the top), after the open ones in open[].
int CollectAotSpreadHolds(int resource, int count, int[] open, int found)
{
    if (!AreAotCpRulesWanted())
    {
        return 0;
    }
    int robots = GetAotRobotTeam();
    bool attacking = robots == GetAotAttackSide();
    int holds;
    for (int index = 0; index < count; index++)
    {
        bool listed;
        for (int row = 0; row < found + holds && !listed; row++)
        {
            listed = open[row] == index;
        }
        if (listed)
        {
            continue;
        }
        bool hold = attacking ? IsAotPointRobots(resource, index) && CanAotHumansTakePoint(resource, index)
            : CanAotTeamTakePoint(resource, index, robots) && !IsAotPointMapLocked(resource, index);
        if (hold)
        {
            open[found + holds++] = index;
        }
    }
    return holds;
}

void LogAotSpreadPlan(const int[] open, int count, int holds)
{
    char plan[96];
    for (int row = 0; row < count + holds; row++)
    {
        Format(plan, sizeof(plan), "%s%s%d:%d", plan, row > 0 ? " " : "", open[row], g_AotSpreadWant[open[row]]);
    }
    Format(plan, sizeof(plan), "%s priority=%d", plan, g_AotSpreadPriority);
    for (int row = count; row < count + holds; row++)
    {
        Format(plan, sizeof(plan), "%s %s=%d", plan, GetAotRobotTeam() == GetAotAttackSide() ? "hold" : "retake", open[row]);
    }
    if (StrEqual(plan, g_AotSpreadPlan))
    {
        return;
    }
    strcopy(g_AotSpreadPlan, sizeof(g_AotSpreadPlan), plan);
    LogMessage("AOT: the robots on %s spread over %d open points (point:markers %s)", g_AotMap, count, plan);
    AotTrace("robot_spread", "open=%d plan=%s", count, plan);
}

// No spread now: the spread markers go, and the robots that followed one pick
// the main marker again.
void StopAotSpread()
{
    if (g_AotSpreadOpen >= 2)
    {
        LogMessage("AOT: the robots on %s are back on one objective", g_AotMap);
        AotTrace("robot_spread", "open=0 plan=none");
    }
    g_AotSpreadOpen = 0;
    g_AotSpreadPriority = -1;
    g_AotSpreadPlan[0] = '\0';
    g_AotSpreadWalkSlot = -1;
    for (int point = 0; point < AOT_MAX_POINTS; point++)
    {
        g_AotSpreadMoved[point] = false;
        g_NextAotSpreadReachAt[point] = 0.0;
    }
    for (int slot = 0; slot < AOT_SPREAD_MAX; slot++)
    {
        int flag = GetAotSpreadFlag(slot);
        if (flag != -1)
        {
            DeleteAotMarkerFlag(flag);
        }
        g_AotSpreadFlag[slot] = INVALID_ENT_REFERENCE;
        g_AotSpreadPoint[slot] = -1;
    }
}

// After the main marker went to the plan's point (objective.inc): the spread
// markers onto the other open points.
void PlaceAotSpreadMarkers()
{
    if (g_AotSpreadOpen < 2)
    {
        StopAotSpread();
        return;
    }
    int have[AOT_MAX_POINTS];
    if (GetAotMarker() != -1 && g_AotMarkerGoalIndex >= 0 && g_AotMarkerGoalIndex < AOT_MAX_POINTS)
    {
        have[g_AotMarkerGoalIndex]++;
    }
    // Markers on a point that still wants them stay; the others are free.
    for (int slot = 0; slot < AOT_SPREAD_MAX; slot++)
    {
        int flag = GetAotSpreadFlag(slot);
        int point = g_AotSpreadPoint[slot];
        if (flag != -1 && point >= 0 && point < AOT_MAX_POINTS && have[point] < g_AotSpreadWant[point])
        {
            have[point]++;
            HoldAotFlagDropped(flag);
        }
        else
        {
            g_AotSpreadPoint[slot] = -1;
        }
    }
    int moved;
    for (int point = 0; point < AOT_MAX_POINTS; point++)
    {
        while (have[point] < g_AotSpreadWant[point] && MoveAotSpreadMarker(point))
        {
            have[point]++;
            moved++;
        }
    }
    // Free markers nobody wants any more.
    for (int slot = 0; slot < AOT_SPREAD_MAX; slot++)
    {
        int flag = GetAotSpreadFlag(slot);
        if (flag != -1 && g_AotSpreadPoint[slot] == -1)
        {
            DeleteAotMarkerFlag(flag);
            g_AotSpreadFlag[slot] = INVALID_ENT_REFERENCE;
        }
    }
    if (moved > 0)
    {
        AotTrace("robot_spread_moved", "markers=%d", moved);
    }
}

// A free marker (one that exists first, so its robots re-route) onto a point.
bool MoveAotSpreadMarker(int point)
{
    int slot = -1;
    for (int row = 0; row < AOT_SPREAD_MAX && slot == -1; row++)
    {
        slot = g_AotSpreadPoint[row] == -1 && GetAotSpreadFlag(row) != -1 ? row : -1;
    }
    for (int row = 0; row < AOT_SPREAD_MAX && slot == -1; row++)
    {
        slot = g_AotSpreadPoint[row] == -1 ? row : -1;
    }
    float origin[3];
    if (slot == -1 || !GetAotPointGoalOrigin(point, origin))
    {
        return false;
    }
    int flag = GetAotSpreadFlag(slot);
    if (flag == -1)
    {
        flag = MakeAotMarkerFlag();
        if (flag == -1)
        {
            return false;
        }
        g_AotSpreadFlag[slot] = AotEntRef(flag);
    }
    if (g_AotSpreadMoved[point])
    {
        origin = g_AotSpreadMovedTo[point];
    }
    else
    {
        MoveAotPointOntoMesh(origin);
    }
    AcceptEntityInput(flag, "ForceDrop");
    TeleportEntity(flag, origin, NULL_VECTOR, NULL_VECTOR);
    SetEntityRenderMode(flag, RENDER_NONE);
    HoldAotFlagDropped(flag);
    g_AotSpreadPoint[slot] = point;
    return true;
}
