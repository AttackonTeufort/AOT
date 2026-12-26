// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ROBOT_SPREAD_REACH_INCLUDED
    #endinput
#endif
#define _AOT_ROBOT_SPREAD_REACH_INCLUDED

// AOT: the robots' way to each marker of robot_spread.inc, walked with the
// script of robot_reach.inc. Included from aot.sp, after robot_spread.inc.

// The next point whose way is due, from its first marker. Between two walks of
// the main marker (robot_reach.inc), whose script and robot this uses.
void StartAotSpreadReach(int client)
{
    for (int point = 0; g_AotSpreadOpen >= 2 && point < AOT_MAX_POINTS; point++)
    {
        int slot = FindAotSpreadSlot(point);
        // The main marker's point too: that walk moves only the main marker.
        if (slot == -1
            || !AotDue(g_NextAotSpreadReachAt[point], g_AotSpreadMoved[point] ? AOT_REACH_MOVED_INTERVAL : AOT_REACH_INTERVAL)
            || !GetAotPointGoalOrigin(point, g_AotSpreadWalkAt))
        {
            continue;
        }
        MoveAotPointOntoMesh(g_AotSpreadWalkAt);
        int flag = GetAotSpreadFlag(slot);
        SetEntProp(flag, Prop_Data, "m_iHealth", AOT_REACH_NONE);
        LoadAotReachScript(client);
        RunAotScript(client, "AotStart(self,EntIndexToHScript(%d),Vector(%f,%f,%f))", flag, g_AotSpreadWalkAt[0], g_AotSpreadWalkAt[1], g_AotSpreadWalkAt[2]);
        if (GetEntProp(flag, Prop_Data, "m_iHealth") == AOT_REACH_WALKING)
        {
            g_AotSpreadWalkSlot = slot;
            g_AotSpreadWalkPoint = point;
        }
        return;
    }
}

int FindAotSpreadSlot(int point)
{
    for (int slot = 0; slot < AOT_SPREAD_MAX; slot++)
    {
        if (g_AotSpreadPoint[slot] == point && GetAotSpreadFlag(slot) != -1)
        {
            return slot;
        }
    }
    return -1;
}

bool IsAotSpreadWalkOn()
{
    return g_AotSpreadWalkSlot != -1;
}

// One frame of that walk. False when none is on.
bool StepAotSpreadReach(int client)
{
    int slot = g_AotSpreadWalkSlot;
    int flag = slot == -1 ? -1 : GetAotSpreadFlag(slot);
    if (flag == -1 || g_AotSpreadPoint[slot] != g_AotSpreadWalkPoint)
    {
        g_AotSpreadWalkSlot = -1;
        return false;
    }
    RunAotScript(client, "AotStep(self,EntIndexToHScript(%d),Vector(%f,%f,%f),%d)", flag, g_AotSpreadWalkAt[0], g_AotSpreadWalkAt[1], g_AotSpreadWalkAt[2], AOT_REACH_AREAS);
    int state = GetEntProp(flag, Prop_Data, "m_iHealth");
    if (state == AOT_REACH_WALKING)
    {
        return true;
    }
    g_AotSpreadWalkSlot = -1;
    // A walk that stayed in the spawn room says nothing about the point; the
    // main marker's walk opens the room.
    if (state == AOT_REACH_FOUND || state == AOT_REACH_MISSED)
    {
        OnAotSpreadReach(flag, g_AotSpreadWalkPoint, state == AOT_REACH_FOUND);
    }
    return true;
}

// Every marker of the point to its place, or, when the robots cannot walk
// there, to where the script put this one.
void OnAotSpreadReach(int flag, int point, bool found)
{
    float at[3];
    at = g_AotSpreadWalkAt;
    if (!found)
    {
        GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", at);
    }
    AotTrace("robot_spread_reach", "found=%d point=%d away=%.0f x=%.0f y=%.0f z=%.0f", found, point, GetVectorDistance(at, g_AotSpreadWalkAt), at[0], at[1], at[2]);
    if (found && !g_AotSpreadMoved[point])
    {
        return;
    }
    if (!found && !g_AotSpreadMoved[point])
    {
        LogMessage("AOT: the robots on %s cannot walk to %.0f %.0f %.0f (point %d); they go for the nearest ground they can reach, %.0f %.0f %.0f", g_AotMap,
            g_AotSpreadWalkAt[0], g_AotSpreadWalkAt[1], g_AotSpreadWalkAt[2], point, at[0], at[1], at[2]);
    }
    g_AotSpreadMoved[point] = !found;
    g_AotSpreadMovedTo[point] = at;
    for (int slot = 0; slot < AOT_SPREAD_MAX; slot++)
    {
        int marker = GetAotSpreadFlag(slot);
        if (marker != -1 && g_AotSpreadPoint[slot] == point)
        {
            TeleportEntity(marker, at, NULL_VECTOR, NULL_VECTOR);
        }
    }
}
