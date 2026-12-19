// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_NAV_DISTANCE_INCLUDED
    #endinput
#endif
#define _AOT_NAV_DISTANCE_INCLUDED

// AOT: walking distances over a map's navigation mesh as read by
// include/navfile.inc, between a team's spawns and every area (Dijkstra's
// shortest paths, from area middle to area middle). The robot Engineers'
// nests use them (engineer_nests.inc).
// A link of the mesh goes one way (a drop is walked down, not up), so the way
// from the spawns to an area and the way from that area back to the spawns
// are measured apart.
// Included from aot.sp.

#include <navfile>

#define AOT_NAV_UNREACHED 999999.0

// The walking distance between the nearest spawn this team uses now and
// every area (AOT_NAV_UNREACHED where there is no way): from the spawns out to
// the area, or with toSpawns from the area to the spawns. Null when no spawn
// of the team stands on the mesh. A spawn tied to a control point is the
// team's only while the team holds that point (IsAotTeamSpawnInUse).
// With outside the way starts at the nearest area outside every spawn room: the
// mesh of koth_slime and pl_wutville_event has no way out of a room, and the
// robots are put outside it (stuck.inc).
ArrayList MeasureAotNavFromSpawns(ArrayList areas, ArrayList links, TFTeam team, bool toSpawns = false, bool outside = false)
{
    // To the spawns: walk the links backwards from them.
    ArrayList firsts = null;
    ArrayList sources = null;
    if (toSpawns)
    {
        sources = ReverseAotNavLinks(areas, links, firsts);
    }
    ArrayList distances = new ArrayList();
    for (int area = 0; area < areas.Length; area++)
    {
        distances.Push(AOT_NAV_UNREACHED);
    }
    // A binary heap of [distance, area]; old rows are skipped when popped.
    ArrayList heap = new ArrayList(2);
    ArrayList rooms = new ArrayList();
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (!IsAotTeamSpawnInUse(entity, team))
        {
            continue;
        }
        float origin[3];
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
        int area = FindAotNavAreaAt(areas, origin);
        if (outside)
        {
            // Many spawns stand on one area: each area is looked from once.
            if (rooms.FindValue(area) != -1)
            {
                continue;
            }
            rooms.Push(area);
            area = FindAotNavAreaOutside(areas, origin);
        }
        if (area != -1 && view_as<float>(distances.Get(area)) > 0.0)
        {
            distances.Set(area, 0.0);
            PushAotNavHeap(heap, 0.0, area);
        }
    }
    delete rooms;
    if (heap.Length == 0)
    {
        delete heap;
        delete distances;
        delete firsts;
        delete sources;
        return null;
    }
    float here[3];
    float there[3];
    while (heap.Length > 0)
    {
        float distance;
        int area = PopAotNavHeap(heap, distance);
        if (distance > view_as<float>(distances.Get(area)))
        {
            continue;
        }
        GetNavFileCenter(areas, area, here);
        int first = toSpawns ? firsts.Get(area) : areas.Get(area, NavArea_Link);
        int last = toSpawns ? firsts.Get(area + 1) : first + areas.Get(area, NavArea_Links);
        for (int link = first; link < last; link++)
        {
            int other = toSpawns ? sources.Get(link) : links.Get(link, 0);
            if (other == -1)
            {
                continue;
            }
            GetNavFileCenter(areas, other, there);
            float through = distance + GetVectorDistance(here, there);
            if (through < view_as<float>(distances.Get(other)))
            {
                distances.Set(other, through);
                PushAotNavHeap(heap, through, other);
            }
        }
    }
    delete heap;
    delete firsts;
    delete sources;
    return distances;
}

// The nearest area with a way on that a robot can be put on outside every spawn
// room, as stuck.inc does; -1 when there is none.
int FindAotNavAreaOutside(ArrayList areas, const float point[3])
{
    int best = -1;
    float nearest;
    float center[3];
    any row[NavArea_Block];
    int count = areas.Length;
    for (int area = 0; area < count; area++)
    {
        areas.GetArray(area, row, NavArea_Block);
        GetNavFileRowCenter(row, center);
        float distance = GetVectorDistance(center, point);
        if ((best == -1 || distance < nearest) && row[NavArea_Links] > 0 && !(row[NavArea_Flags] & AOT_EXIT_NAV_AVOID)
            && GetNavFileRowWidth(row) >= AOT_EXIT_NAV_WIDTH && !IsAotInRespawnRoom(center))
        {
            nearest = distance;
            best = area;
        }
    }
    return best;
}

// A switched-on spawn of this team that TF2 would use now: one tied to a
// control point (cp_foundry's forward rooms) counts only while the team holds
// the point, else the far side's forward rooms would count as the team's.
bool IsAotTeamSpawnInUse(int entity, TFTeam team)
{
    if (GetEntProp(entity, Prop_Send, "m_iTeamNum") != view_as<int>(team) || GetEntProp(entity, Prop_Data, "m_bDisabled"))
    {
        return false;
    }
    char point[64];
    GetEntPropString(entity, Prop_Data, "m_iszControlPointName", point, sizeof(point));
    if (point[0] == '\0')
    {
        return true;
    }
    char name[64];
    int other = -1;
    while ((other = FindEntityByClassname(other, "team_control_point")) != -1)
    {
        GetEntPropString(other, Prop_Data, "m_iName", name, sizeof(name));
        if (StrEqual(name, point, false))
        {
            return GetEntProp(other, Prop_Send, "m_iTeamNum") == view_as<int>(team);
        }
    }
    return true;
}

// The links turned around: for each area in turn, the areas with a link to
// it. The run of an area starts at firsts[area] and ends before
// firsts[area + 1]; firsts is a new list the caller owns, like the result.
ArrayList ReverseAotNavLinks(ArrayList areas, ArrayList links, ArrayList &firsts)
{
    int count = areas.Length;
    firsts = new ArrayList();
    for (int area = 0; area <= count; area++)
    {
        firsts.Push(0);
    }
    for (int area = 0; area < count; area++)
    {
        int first = areas.Get(area, NavArea_Link);
        int last = first + areas.Get(area, NavArea_Links);
        for (int link = first; link < last; link++)
        {
            int other = links.Get(link, 0);
            if (other != -1)
            {
                firsts.Set(other + 1, view_as<int>(firsts.Get(other + 1)) + 1);
            }
        }
    }
    for (int area = 0; area < count; area++)
    {
        firsts.Set(area + 1, view_as<int>(firsts.Get(area + 1)) + view_as<int>(firsts.Get(area)));
    }
    ArrayList sources = new ArrayList();
    sources.Resize(firsts.Get(count));
    ArrayList next = firsts.Clone();
    for (int area = 0; area < count; area++)
    {
        int first = areas.Get(area, NavArea_Link);
        int last = first + areas.Get(area, NavArea_Links);
        for (int link = first; link < last; link++)
        {
            int other = links.Get(link, 0);
            if (other != -1)
            {
                int at = next.Get(other);
                sources.Set(at, area);
                next.Set(other, at + 1);
            }
        }
    }
    delete next;
    return sources;
}

// The area under this point (the closest one in height), else the area with
// the nearest middle.
int FindAotNavAreaAt(ArrayList areas, const float point[3])
{
    int under = -1;
    float underGap = 160.0;
    int nearest = -1;
    float nearestGap = 1000.0;
    float center[3];
    // One list call per area (#92): this runs for every spawn over the whole mesh.
    any row[NavArea_Block];
    int count = areas.Length;
    for (int area = 0; area < count; area++)
    {
        areas.GetArray(area, row, NavArea_Block);
        float nwx = view_as<float>(row[NavArea_NwX]);
        float nwy = view_as<float>(row[NavArea_NwY]);
        float sex = view_as<float>(row[NavArea_SeX]);
        float sey = view_as<float>(row[NavArea_SeY]);
        if (point[0] >= nwx && point[0] <= sex && point[1] >= nwy && point[1] <= sey)
        {
            float gap = FloatAbs(GetNavFileRowZ(row, point[0], point[1]) - point[2]);
            if (gap < underGap)
            {
                underGap = gap;
                under = area;
            }
        }
        // The middle is no nearer than it is across: skip the height then.
        float dx = (nwx + sex) * 0.5 - point[0];
        float dy = (nwy + sey) * 0.5 - point[1];
        if (dx * dx + dy * dy >= nearestGap * nearestGap)
        {
            continue;
        }
        GetNavFileRowCenter(row, center);
        float gap = GetVectorDistance(center, point);
        if (gap < nearestGap)
        {
            nearestGap = gap;
            nearest = area;
        }
    }
    return under != -1 ? under : nearest;
}

void PushAotNavHeap(ArrayList heap, float distance, int area)
{
    int row[2];
    row[0] = view_as<int>(distance);
    row[1] = area;
    int index = heap.PushArray(row, 2);
    while (index > 0)
    {
        int parent = (index - 1) / 2;
        if (view_as<float>(heap.Get(parent, 0)) <= distance)
        {
            break;
        }
        heap.SwapAt(index, parent);
        index = parent;
    }
}

int PopAotNavHeap(ArrayList heap, float &distance)
{
    distance = heap.Get(0, 0);
    int area = heap.Get(0, 1);
    int last = heap.Length - 1;
    heap.SwapAt(0, last);
    heap.Erase(last);
    int index = 0;
    int count = heap.Length;
    int left = 1;
    while (left < count)
    {
        int child = left;
        if (left + 1 < count && view_as<float>(heap.Get(left + 1, 0)) < view_as<float>(heap.Get(left, 0)))
        {
            child = left + 1;
        }
        if (view_as<float>(heap.Get(index, 0)) <= view_as<float>(heap.Get(child, 0)))
        {
            break;
        }
        heap.SwapAt(index, child);
        index = child;
        left = index * 2 + 1;
    }
    return area;
}
