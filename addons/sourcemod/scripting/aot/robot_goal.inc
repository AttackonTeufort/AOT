// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ROBOT_GOAL_INCLUDED
    #endinput
#endif
#define _AOT_ROBOT_GOAL_INCLUDED

// AOT: the place the robots walk to on a map with no flag, read from the
// map's own objective every second:
//   - Payload: the cart of the stage being played, which they push by
//     standing next to it;
//   - King of the Hill: the hill;
//   - control points: the next point the robots may capture, walking the
//     chain from their base point towards the defenders', so the points fall
//     in order (BLU towards RED, or RED towards BLU when reversed, as in
//     robot_team.inc). With two or more points open at once, the robots
//     spread over all of them (robot_spread.inc).
// With the humans attacking as BLU the robots defend, and the place is where BLU
// is to be stopped: a Tank of BLU's while one is out, else the same cart, hill
// or point.
// objective.inc puts the robots' marker there. A robot cannot path into RED's
// spawn room (TF2's bot path cost refuses an enemy spawn room), so a marker on
// a merc there left every robot standing in its own spawn room, where it
// cannot be hurt (cp_badlands, AOT alone).
// Included from aot.sp, after map_rules.inc.

// MAX_PREVIOUS_POINTS in the SDK: with AOT_MAX_POINTS (map_rules.inc), the
// shape of the objective resource's point arrays (team_objectiveresource.h).
#define AOT_GOAL_MAX_PREVIOUS 3

// The enabled payload watcher of the stage being played, BLU's first, or -1.
int FindAotPayloadWatcher()
{
    int watcher = -1;
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "team_train_watcher")) != -1)
    {
        if (GetEntProp(entity, Prop_Data, "m_bDisabled"))
        {
            continue;
        }
        if (watcher == -1 || GetEntProp(entity, Prop_Send, "m_iTeamNum") == GetAotAttackSide())
        {
            watcher = entity;
        }
    }
    return watcher;
}

// The cart BLU pushes now, or -1.
int FindAotPayloadCart()
{
    int watcher = FindAotPayloadWatcher();
    return watcher != -1 ? GetAotWatcherCart(watcher) : -1;
}

int GetAotPointArray(int resource, const char[] prop, int element)
{
    return GetEntProp(resource, Prop_Send, prop, _, element);
}

// The point is the attacking side's (BLU's, or RED's when reversed).
bool IsAotPointBlu(int resource, int index)
{
    return GetAotPointArray(resource, "m_iOwner", index) == GetAotAttackSide();
}

// The robots' side may capture this point now: not theirs, the team is
// allowed to cap it, it is in the round being played (maps with stages), and
// every point the map makes it take first is theirs. A point whose first
// required point is itself needs nothing first: TF2's TeamMayCapturePoint
// reads it the same way (the first point of each stage on cp_dustbowl,
// cp_gravelpit's A and B, cp_egypt_final).
bool CanAotBluTakePoint(int resource, int index)
{
    return CanAotTeamTakePoint(resource, index, GetAotAttackSide());
}

// The same for either team. A point AOT's gate shuts for the humans
// (cp_gate.inc) is still theirs to take next, and the robots still defend it.
bool CanAotTeamTakePoint(int resource, int index, int team)
{
    if (GetAotPointArray(resource, "m_iOwner", index) == team)
    {
        return false;
    }
    if (!GetAotPointArray(resource, "m_bTeamCanCap", index + team * AOT_MAX_POINTS) && !IsAotCpHeld(index, team))
    {
        return false;
    }
    if (HasEntProp(resource, Prop_Send, "m_bPlayingMiniRounds") && GetEntProp(resource, Prop_Send, "m_bPlayingMiniRounds") && !GetAotPointArray(resource, "m_bInMiniRound", index))
    {
        return false;
    }
    int base = index * AOT_GOAL_MAX_PREVIOUS + team * AOT_MAX_POINTS * AOT_GOAL_MAX_PREVIOUS;
    if (GetAotPointArray(resource, "m_iPreviousPoints", base) == index)
    {
        return true;
    }
    for (int slot = 0; slot < AOT_GOAL_MAX_PREVIOUS; slot++)
    {
        int previous = GetAotPointArray(resource, "m_iPreviousPoints", slot + base);
        if (previous >= 0 && previous < AOT_MAX_POINTS && GetAotPointArray(resource, "m_iOwner", previous) != team)
        {
            return false;
        }
    }
    return true;
}

// Locked by the map, not by AOT's gate on the humans' next point.
bool IsAotPointMapLocked(int resource, int index)
{
    return GetAotPointArray(resource, "m_bCPLocked", index) && !IsAotCpLockedByAot(index);
}

// The index of the point the robots go for next, or -1.
int FindAotGoalPointIndex()
{
    int resource = GetAotObjectiveResource();
    if (resource == -1)
    {
        return -1;
    }
    int count = GetEntProp(resource, Prop_Send, "m_iNumControlPoints");
    if (count > AOT_MAX_POINTS)
    {
        count = AOT_MAX_POINTS;
    }
    if (count <= 0)
    {
        return -1;
    }
    if (count == 1 || IsAotKothMap())
    {
        // The hill, held or not: the robots take it or stand on it.
        return 0;
    }
    // bluBase is the robots' base point, redBase the defenders'.
    int bluBase = GetAotPointArray(resource, "m_iBaseControlPoints", GetAotAttackSide());
    int redBase = GetAotPointArray(resource, "m_iBaseControlPoints", GetAotDefendTeam());
    if (bluBase >= 0 && bluBase < count && redBase >= 0 && redBase < count && bluBase != redBase)
    {
        // A chain of points between the two bases (five control points): the
        // first one on the way to the defenders' base that is not the robots'.
        int step = redBase > bluBase ? 1 : -1;
        for (int index = bluBase; index != redBase + step; index += step)
        {
            if (!IsAotPointBlu(resource, index))
            {
                return index;
            }
        }
        return redBase;
    }
    // Attack and defend points: the open one with the lowest index, else
    // the lowest one BLU may take at all.
    int locked = -1;
    for (int index = 0; index < count; index++)
    {
        if (!CanAotBluTakePoint(resource, index))
        {
            continue;
        }
        if (!IsAotPointMapLocked(resource, index))
        {
            return index;
        }
        if (locked == -1)
        {
            locked = index;
        }
    }
    return locked;
}

// The middle of an entity's box, in the world.
void GetAotEntityCenter(int entity, float center[3])
{
    float mins[3];
    float maxs[3];
    GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", center);
    GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
    for (int axis = 0; axis < 3; axis++)
    {
        center[axis] += (mins[axis] + maxs[axis]) * 0.5;
    }
}

bool AotGoalGroundFilter(int entity, int contentsMask)
{
    return entity > MaxClients;
}

// The floor under a point (the middle of a capture area hangs in the air).
void DropAotGoalToGround(float origin[3])
{
    float below[3];
    below = origin;
    below[2] -= 512.0;
    TR_TraceRayFilter(origin, below, MASK_PLAYERSOLID_BRUSHONLY, RayType_EndPoint, AotGoalGroundFilter);
    if (TR_DidHit() && !TR_StartSolid())
    {
        TR_GetEndPosition(origin);
        origin[2] += 8.0;
    }
}

// BLU's Tank, for the robots that defend against it; -1 when none is out.
int FindAotTankToStop()
{
    if (!IsAotBluAttack() || g_AotTanks == null)
    {
        return -1;
    }
    for (int row = 0; row < g_AotTanks.Length; row++)
    {
        int tank = EntRefToEntIndex(g_AotTanks.Get(row, 0));
        if (tank != INVALID_ENT_REFERENCE)
        {
            return tank;
        }
    }
    return -1;
}

// The robots' goal on this map: where to put the marker, what it is ("tank",
// "cart", "hill" or "point") and the point index (-1 for a cart or a Tank). False when the map
// has neither a cart nor a point.
bool FindAotRobotGoal(float origin[3], char[] kind, int maxlen, int &index)
{
    index = -1;
    int tank = FindAotTankToStop();
    if (tank != -1)
    {
        strcopy(kind, maxlen, "tank");
        GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", origin);
        DropAotGoalToGround(origin);
        return true;
    }
    // RD, PD, SD, PASS Time, Arena, VSH and ZI: the mode's own goal (mode_goals.inc).
    if (FindAotModeGoal(origin, kind, maxlen, index))
    {
        return true;
    }
    // The stage's push zone, as the map hands the cart on (payload_cart.inc).
    if (FindAotCartGoal(origin))
    {
        strcopy(kind, maxlen, "cart");
        return true;
    }
    if (FindEntityByClassname(-1, "team_train_watcher") != -1)
    {
        // A payload map between stages: no cart to push yet.
        return false;
    }
    // Two or more open points: the robots spread over them (robot_spread.inc)
    // and the main marker takes the one they are closest to taking.
    index = PlanAotSpread();
    if (index == -1)
    {
        index = FindAotGoalPointIndex();
    }
    if (index == -1 || !GetAotPointGoalOrigin(index, origin))
    {
        index = -1;
        return false;
    }
    strcopy(kind, maxlen, IsAotKothMap() ? "hill" : "point");
    return true;
}

// Where the robots stand to take a point: the middle of its capture area, on
// the floor. False when the map has no point with this index.
bool GetAotPointGoalOrigin(int index, float origin[3])
{
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        if (GetEntProp(point, Prop_Data, "m_iPointIndex") == index)
        {
            break;
        }
    }
    if (point == -1)
    {
        return false;
    }
    int area = FindAotCaptureArea(point);
    if (area != -1)
    {
        GetAotEntityCenter(area, origin);
    }
    else
    {
        GetEntPropVector(point, Prop_Data, "m_vecAbsOrigin", origin);
    }
    DropAotGoalToGround(origin);
    return true;
}
