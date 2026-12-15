// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_ROUTE_INCLUDED
    #endinput
#endif
#define _AOT_TANK_ROUTE_INCLUDED

// AOT Tank: planning the route, and Payload routes along the cart's track.
// Included from aot.sp.

// ---- Route planning ------------------------------------------------------------------

void PlanAotTankRoute()
{
    g_AotTankRoute.Clear();
    ClearAotTankPoints();
    g_AotTankRoutePayload = false;
    strcopy(g_AotTankRouteKind, sizeof(g_AotTankRouteKind), "none");
    char reason[128];
    // Tanks run only on payload maps, along the cart's track (owner, 1 Dec
    // 2026). Every other map has no route, so its Tanks are kept out. With the
    // humans attacking as BLU (blu_attack.inc) the robots defend, and a Tank
    // has nothing to push: kept out too.
    if (IsAotBluAttack())
    {
        strcopy(reason, sizeof(reason), "the humans attack");
    }
    else if (FindEntityByClassname(-1, "team_train_watcher") != -1)
    {
        g_AotTankRoutePayload = true;
        if (PlanAotTankPayloadRoute(reason, sizeof(reason)))
        {
            strcopy(g_AotTankRouteKind, sizeof(g_AotTankRouteKind), "payload");
        }
    }
    else
    {
        strcopy(reason, sizeof(reason), "not a payload map");
    }
    if (g_AotTankRoute.Length < 2)
    {
        g_AotTankRoute.Clear();
        ClearAotTankPoints();
        strcopy(g_AotTankRouteKind, sizeof(g_AotTankRouteKind), "none");
        LogMessage("AOT: no Tank route on %s (%s); Tanks of this mission are skipped here", g_AotMap, reason);
        AotTrace("aot_tank_route", "kind=none nodes=0 reason=%s", reason);
        return;
    }
    float start[3];
    float end[3];
    g_AotTankRoute.GetArray(0, start, 3);
    g_AotTankRoute.GetArray(g_AotTankRoute.Length - 1, end, 3);
    float length = GetAotTankRouteLength();
    LogMessage("AOT: Tank route on %s along the cart's track: %d nodes, %.0f units, %.0f %.0f %.0f to %.0f %.0f %.0f",
        g_AotMap, g_AotTankRoute.Length, length, start[0], start[1], start[2], end[0], end[1], end[2]);
    AotTrace("aot_tank_route", "kind=%s nodes=%d length=%.0f sx=%.0f sy=%.0f sz=%.0f ex=%.0f ey=%.0f ez=%.0f",
        g_AotTankRouteKind, g_AotTankRoute.Length, length, start[0], start[1], start[2], end[0], end[1], end[2]);
}

float GetAotTankRouteLength()
{
    float length;
    float a[3];
    float b[3];
    for (int index = 1; index < g_AotTankRoute.Length; index++)
    {
        g_AotTankRoute.GetArray(index - 1, a, 3);
        g_AotTankRoute.GetArray(index, b, 3);
        length += GetVectorDistance(a, b);
    }
    return length;
}

// Adds a point unless it is right next to the one before. The last point of
// a route always goes in, in place of a neighbour that is too close.
void PushAotTankPoint(const float point[3], bool last = false)
{
    int count = g_AotTankRoute.Length;
    if (count > 0)
    {
        float before[3];
        g_AotTankRoute.GetArray(count - 1, before, 3);
        if (GetVectorDistance(before, point) < AOT_TANK_NODE_SPACING)
        {
            if (!last || count < 2)
            {
                return;
            }
            g_AotTankRoute.Erase(count - 1);
        }
    }
    g_AotTankRoute.PushArray(point, 3);
}

// The enabled watcher of the robots' team (BLU, RED reversed) of the current stage, and the track it watches.
bool PlanAotTankPayloadRoute(char[] reason, int maxlen)
{
    int watcher = -1;
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "team_train_watcher")) != -1)
    {
        if (GetEntProp(entity, Prop_Data, "m_bDisabled"))
        {
            continue;
        }
        if (watcher == -1 || GetEntProp(entity, Prop_Send, "m_iTeamNum") == GetAotRobotTeam())
        {
            watcher = entity;
        }
    }
    if (watcher == -1)
    {
        strcopy(reason, maxlen, "no enabled team_train_watcher");
        return false;
    }
    char startName[128];
    char goalName[128];
    char trainName[128];
    GetEntPropString(watcher, Prop_Data, "m_iszStartNode", startName, sizeof(startName));
    GetEntPropString(watcher, Prop_Data, "m_iszGoalNode", goalName, sizeof(goalName));
    GetEntPropString(watcher, Prop_Data, "m_iszTrain", trainName, sizeof(trainName));
    int start = startName[0] != '\0' ? FindAotEntityByName(startName, "path_track") : -1;
    if (start == -1 && trainName[0] != '\0')
    {
        // The cart's own first node.
        int cart = FindAotEntityByName(trainName, "func_tracktrain");
        if (cart != -1)
        {
            GetEntPropString(cart, Prop_Data, "m_target", startName, sizeof(startName));
            start = startName[0] != '\0' ? FindAotEntityByName(startName, "path_track") : -1;
        }
    }
    if (start == -1)
    {
        FormatEx(reason, maxlen, "the cart's start node %s is missing", startName);
        return false;
    }
    int goal = goalName[0] != '\0' ? FindAotEntityByName(goalName, "path_track") : -1;

    // Breadth first over "next" and "alternate" links from the start: the
    // shortest way that reaches the goal, whatever branch or disabled node
    // the map has switched to right now. Loops end there too.
    ArrayList nodes = new ArrayList();
    ArrayList parents = new ArrayList();
    nodes.Push(start);
    parents.Push(-1);
    int found = -1;
    for (int cursor = 0; cursor < nodes.Length && nodes.Length < AOT_TANK_MAX_TRACK; cursor++)
    {
        int node = nodes.Get(cursor);
        if (node == goal)
        {
            found = cursor;
            break;
        }
        int links[2];
        links[0] = GetEntPropEnt(node, Prop_Data, "m_pnext");
        links[1] = GetEntPropEnt(node, Prop_Data, "m_paltpath");
        for (int link = 0; link < 2; link++)
        {
            if (links[link] > MaxClients && nodes.FindValue(links[link]) == -1)
            {
                nodes.Push(links[link]);
                parents.Push(cursor);
            }
        }
    }
    int last = found;
    if (last == -1)
    {
        // No goal node (or none reachable): the plain "next" chain to its
        // end, as far as it goes without a loop.
        nodes.Clear();
        parents.Clear();
        int node = start;
        while (node > MaxClients && nodes.FindValue(node) == -1 && nodes.Length < AOT_TANK_MAX_TRACK)
        {
            parents.Push(nodes.Length - 1);
            nodes.Push(node);
            node = GetEntPropEnt(node, Prop_Data, "m_pnext");
        }
        last = nodes.Length - 1;
        LogMessage("AOT: the goal node %s of %s is not reachable from %s; the Tank follows the track to its end", goalName, g_AotMap, startName);
    }
    int order[AOT_TANK_MAX_TRACK];
    int count;
    for (int cursor = last; cursor != -1 && count < AOT_TANK_MAX_TRACK; cursor = parents.Get(cursor))
    {
        order[count++] = nodes.Get(cursor);
    }
    delete nodes;
    delete parents;
    float point[3];
    for (int index = count - 1; index >= 0; index--)
    {
        GetEntPropVector(order[index], Prop_Data, "m_vecAbsOrigin", point);
        PushAotTankPoint(point, index == 0);
    }
    if (g_AotTankRoute.Length > AOT_TANK_MAX_NODES)
    {
        ThinAotTankRoute();
    }
    if (g_AotTankRoute.Length < 2)
    {
        FormatEx(reason, maxlen, "the cart's track from %s has fewer than two nodes", startName);
        return false;
    }
    // The checkpoints on it (tank_points.inc), from the cart's own nodes.
    ArrayList track = new ArrayList();
    for (int index = count - 1; index >= 0; index--)
    {
        track.Push(order[index]);
    }
    PlanAotTankPoints(watcher, track);
    delete track;
    return true;
}

// Keeps every other middle point until the route fits.
void ThinAotTankRoute()
{
    while (g_AotTankRoute.Length > AOT_TANK_MAX_NODES)
    {
        for (int index = g_AotTankRoute.Length - 2; index >= 1; index -= 2)
        {
            g_AotTankRoute.Erase(index);
        }
    }
}
