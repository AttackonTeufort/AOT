// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_POINTS_INCLUDED
    #endinput
#endif
#define _AOT_TANK_POINTS_INCLUDED

// AOT Tank: the cart's checkpoints. Included from aot.sp.
//
// On a payload map the cart takes each checkpoint as it passes, and the map
// runs its own logic on that capture: it opens the gates further down the
// track and moves the attackers' spawn forward. The Tank follows a copy of the
// track (tank.inc), so it never runs that logic, and the gates stayed shut in
// front of it and of the robots behind it (players, Dec 2026).
// The Tank now takes each checkpoint when it reaches it, as the cart would:
// the point goes to the robots' team (BLU, or RED on a reversed map) through
// its SetOwner input, which fires the point's OnCapTeam and OnOwnerChangedToTeam
// outputs that the map's gates hang on (map_swap.inc renames them reversed).
// The cart's path_track outputs are not fired: they also drive the hidden
// cart. The defenders' last point is left to the Tank's bomb deploy, which loses the
// wave as it did before; an earlier checkpoint loses nothing (outcome.inc).
// Every wave starts with the map's own layout again (map_rules.inc), so the
// points and gates are back for the next wave.
//
// Which node is a checkpoint: the team_train_watcher's linked_pathtrack_N and
// linked_cp_N pairs, what TF2's payload HUD uses. A map without them gets its
// defenders' and neutral points matched to the track node nearest each, within
// AOT_TANK_POINT_REACH.

#define AOT_TANK_WATCHER_LINKS 8
#define AOT_TANK_POINT_REACH 256.0

// [route node index, point reference, failure logged, cart node index]
ArrayList g_AotTankPoints;

void ClearAotTankPoints()
{
    if (g_AotTankPoints == null)
    {
        g_AotTankPoints = new ArrayList(4);
    }
    g_AotTankPoints.Clear();
}

// After the route is made: track holds the cart's own path_track entities in
// track order, start to goal, each with its route node index.
void PlanAotTankPoints(int watcher, ArrayList track)
{
    ClearAotTankPoints();
    // [track position, point reference]
    ArrayList found = new ArrayList(2);
    char how[16] = "linked";
    char field[48];
    char trackName[128];
    char pointName[128];
    for (int link = 0; link < AOT_TANK_WATCHER_LINKS; link++)
    {
        FormatEx(field, sizeof(field), "m_iszLinkedPathTracks[%d]", link);
        if (!HasEntProp(watcher, Prop_Data, field))
        {
            break;
        }
        GetEntPropString(watcher, Prop_Data, field, trackName, sizeof(trackName));
        FormatEx(field, sizeof(field), "m_iszLinkedCPs[%d]", link);
        if (!HasEntProp(watcher, Prop_Data, field))
        {
            break;
        }
        GetEntPropString(watcher, Prop_Data, field, pointName, sizeof(pointName));
        if (trackName[0] == '\0' || pointName[0] == '\0')
        {
            continue;
        }
        int point = FindAotEntityByName(pointName, "team_control_point");
        int position = FindAotTankTrackNamed(track, trackName);
        if (point != -1 && position != -1)
        {
            AddAotTankPointFound(found, position, point);
        }
    }
    if (found.Length == 0)
    {
        strcopy(how, sizeof(how), "nearest");
        float spot[3];
        float node[3];
        int point = -1;
        while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
        {
            if (GetEntProp(point, Prop_Data, "m_iDefaultOwner") == GetAotAttackSide())
            {
                continue;
            }
            GetEntPropVector(point, Prop_Data, "m_vecAbsOrigin", spot);
            int position = -1;
            float best = AOT_TANK_POINT_REACH;
            for (int index = 0; index < track.Length; index++)
            {
                GetEntPropVector(track.Get(index, 0), Prop_Data, "m_vecAbsOrigin", node);
                float distance = GetVectorDistance(spot, node);
                if (distance < best)
                {
                    best = distance;
                    position = index;
                }
            }
            if (position != -1)
            {
                AddAotTankPointFound(found, position, point);
            }
        }
    }
    found.SortCustom(SortAotTankPointsFound);
    // Each checkpoint at the route node of its own cart node, in track
    // order: a looping track does not send a later checkpoint back to an
    // early node.
    for (int row = 0; row < found.Length; row++)
    {
        int position = found.Get(row, 0);
        int added = g_AotTankPoints.Push(track.Get(position, 1));
        g_AotTankPoints.Set(added, found.Get(row, 1), 1);
        g_AotTankPoints.Set(added, false, 2);
        g_AotTankPoints.Set(added, position, 3);
    }
    delete found;
    if (g_AotTankPoints.Length > 0)
    {
        LogMessage("AOT: a Tank on %s takes %d checkpoints of the cart's track as it reaches them (%s)", g_AotMap, g_AotTankPoints.Length, how);
    }
    AotTrace("aot_tank_points", "count=%d how=%s", g_AotTankPoints.Length, how);
}

int FindAotTankTrackNamed(ArrayList track, const char[] name)
{
    char target[128];
    for (int index = 0; index < track.Length; index++)
    {
        GetEntPropString(track.Get(index, 0), Prop_Data, "m_iName", target, sizeof(target));
        if (StrEqual(target, name))
        {
            return index;
        }
    }
    return -1;
}

public int SortAotTankPointsFound(int index1, int index2, Handle array, Handle hndl)
{
    ArrayList found = view_as<ArrayList>(array);
    return found.Get(index1, 0) - found.Get(index2, 0);
}

void AddAotTankPointFound(ArrayList found, int position, int point)
{
    int reference = AotEntRef(point);
    for (int row = 0; row < found.Length; row++)
    {
        if (found.Get(row, 1) == reference)
        {
            return;
        }
    }
    int added = found.Push(position);
    found.Set(added, reference, 1);
}

// Every second, for each Tank: the checkpoints up to the node it has reached.
// The capture is a robot's near the Tank, as the cart's is its pushers': TF2
// then plays it as a capture (github.com/AttackonTeufort/AOT/issues/80): the
// point's capture sound, the announcer to both teams, the HUD's flash and the
// kill feed's line (teamplay_point_captured), and the point's
// OnOwnerChangedToTeam outputs. Set by the Tank itself it was silent. With
// no robot in the game it still is.
void TakeAotTankPoints(int tank, int best)
{
    if (g_AotTankPoints == null)
    {
        return;
    }
    char name[64];
    for (int row = 0; row < g_AotTankPoints.Length; row++)
    {
        if (g_AotTankPoints.Get(row, 0) > best)
        {
            break;
        }
        int point = EntRefToEntIndex(g_AotTankPoints.Get(row, 1));
        if (point == INVALID_ENT_REFERENCE || GetEntProp(point, Prop_Send, "m_iTeamNum") == GetAotAttackSide())
        {
            continue;
        }
        int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
        if (index == GetAotGoalPointIndex())
        {
            continue;
        }
        GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
        int capper = FindAotTankCapper(tank);
        SetVariantInt(GetAotAttackSide());
        AcceptEntityInput(point, "SetOwner", capper != -1 ? capper : tank, capper != -1 ? capper : tank);
        if (GetEntProp(point, Prop_Send, "m_iTeamNum") == GetAotAttackSide())
        {
            if (capper != -1)
            {
                LogMessage("AOT: a Tank on %s took checkpoint %s (point %d), credited to %N", g_AotMap, name, index, capper);
            }
            else
            {
                LogMessage("AOT: a Tank on %s took checkpoint %s (point %d), with no player of its team to credit", g_AotMap, name, index);
            }
            AotTrace("aot_tank_point", "point=%d name=%s node=%d capper=%d", index, name, best + 1, capper);
        }
        else if (!g_AotTankPoints.Get(row, 2))
        {
            g_AotTankPoints.Set(row, true, 2);
            LogMessage("AOT: a Tank on %s could not take checkpoint %s (point %d, locked)", g_AotMap, name, index);
        }
    }
}

// The attacking side's player nearest the Tank, alive first, or -1.
int FindAotTankCapper(int tank)
{
    float origin[3];
    float at[3];
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", origin);
    int best = -1;
    float bestDistance = -1.0;
    bool bestAlive = false;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || GetClientTeam(client) != GetAotAttackSide())
        {
            continue;
        }
        bool alive = IsPlayerAlive(client);
        GetClientAbsOrigin(client, at);
        float distance = GetVectorDistance(origin, at);
        if (best == -1 || (alive && !bestAlive) || (alive == bestAlive && distance < bestDistance))
        {
            best = client;
            bestDistance = distance;
            bestAlive = alive;
        }
    }
    return best;
}
