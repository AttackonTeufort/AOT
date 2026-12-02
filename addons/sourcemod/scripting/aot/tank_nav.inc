#if defined _AOT_TANK_NAV_INCLUDED
    #endinput
#endif
#define _AOT_TANK_NAV_INCLUDED

// AOT Tank: reading the map's navigation mesh.
// Included from aot.sp.

// ---- Routes over the navigation mesh -------------------------------------------------

#include <navfile>

// Nav areas: one NavArea_Block row each (include/navfile.inc).
ArrayList g_AotNavAreas;
// Links: [area index, direction]
ArrayList g_AotNavLinks;

#define AOT_NAV_ID NavArea_Id
#define AOT_NAV_NWX NavArea_NwX
#define AOT_NAV_NWY NavArea_NwY
#define AOT_NAV_NWZ NavArea_NwZ
#define AOT_NAV_SEX NavArea_SeX
#define AOT_NAV_SEY NavArea_SeY
#define AOT_NAV_SEZ NavArea_SeZ
#define AOT_NAV_NEZ NavArea_NeZ
#define AOT_NAV_SWZ NavArea_SwZ
#define AOT_NAV_FLAGS NavArea_Flags
#define AOT_NAV_LINK NavArea_Link
#define AOT_NAV_LINKS NavArea_Links
#define AOT_NAV_BLOCK NavArea_Block

#define AOT_NAV_CROUCH NAVFILE_MESH_CROUCH
#define AOT_NAV_JUMP NAVFILE_MESH_JUMP

// The game's own navigation file for this map, read by the shared reader.
bool LoadAotNav(char[] reason, int maxlen)
{
    return LoadNavFileAreas(g_AotMap, g_AotNavAreas, g_AotNavLinks, reason, maxlen);
}

float GetAotNavFloat(int area, int field)
{
    return GetNavFileFloat(g_AotNavAreas, area, field);
}

// Height of an area at x, y, from its four corners.
float GetAotNavZ(int area, float x, float y)
{
    return GetNavFileZ(g_AotNavAreas, area, x, y);
}

void GetAotNavCenter(int area, float center[3])
{
    GetNavFileCenter(g_AotNavAreas, area, center);
}

// The area under a point, or the nearest one.
int FindAotNavArea(const float point[3])
{
    int best = -1;
    float bestScore;
    for (int area = 0; area < g_AotNavAreas.Length; area++)
    {
        float score;
        if (point[0] >= GetAotNavFloat(area, AOT_NAV_NWX) && point[0] <= GetAotNavFloat(area, AOT_NAV_SEX)
            && point[1] >= GetAotNavFloat(area, AOT_NAV_NWY) && point[1] <= GetAotNavFloat(area, AOT_NAV_SEY))
        {
            float z = GetAotNavZ(area, point[0], point[1]);
            if (z > point[2] + 72.0)
            {
                continue;
            }
            score = point[2] - z;
        }
        else
        {
            float center[3];
            GetAotNavCenter(area, center);
            score = 1000.0 + GetVectorDistance(center, point);
        }
        if (best == -1 || score < bestScore)
        {
            best = area;
            bestScore = score;
        }
    }
    return best;
}

// Where the edge between two neighbouring areas is crossed: the middle of
// their shared stretch, on the side "dir" (north, east, south, west) of from.
void GetAotNavPortal(int from, int to, int dir, float point[3])
{
    float lo;
    float hi;
    if (dir == 0 || dir == 2)
    {
        lo = AotTankMax(GetAotNavFloat(from, AOT_NAV_NWX), GetAotNavFloat(to, AOT_NAV_NWX));
        hi = AotTankMin(GetAotNavFloat(from, AOT_NAV_SEX), GetAotNavFloat(to, AOT_NAV_SEX));
        point[0] = hi >= lo ? (lo + hi) * 0.5 : (GetAotNavFloat(to, AOT_NAV_NWX) + GetAotNavFloat(to, AOT_NAV_SEX)) * 0.5;
        point[1] = GetAotNavFloat(from, dir == 0 ? AOT_NAV_NWY : AOT_NAV_SEY);
    }
    else
    {
        lo = AotTankMax(GetAotNavFloat(from, AOT_NAV_NWY), GetAotNavFloat(to, AOT_NAV_NWY));
        hi = AotTankMin(GetAotNavFloat(from, AOT_NAV_SEY), GetAotNavFloat(to, AOT_NAV_SEY));
        point[1] = hi >= lo ? (lo + hi) * 0.5 : (GetAotNavFloat(to, AOT_NAV_NWY) + GetAotNavFloat(to, AOT_NAV_SEY)) * 0.5;
        point[0] = GetAotNavFloat(from, dir == 1 ? AOT_NAV_SEX : AOT_NAV_NWX);
    }
    point[2] = GetAotNavZ(to, point[0], point[1]);
}

float AotTankMax(float a, float b)
{
    return a > b ? a : b;
}

float AotTankMin(float a, float b)
{
    return a < b ? a : b;
}

// Open list of the search: a binary heap of [cost estimate, area].
void PushAotNavHeap(ArrayList heap, float cost, int area)
{
    int slot = heap.Length;
    heap.Push(cost);
    heap.Set(slot, area, 1);
    while (slot > 0)
    {
        int parent = (slot - 1) / 2;
        if (view_as<float>(heap.Get(parent, 0)) <= cost)
        {
            break;
        }
        heap.SwapAt(parent, slot);
        slot = parent;
    }
}

int PopAotNavHeap(ArrayList heap)
{
    int area = heap.Get(0, 1);
    int last = heap.Length - 1;
    heap.SwapAt(0, last);
    heap.Erase(last);
    int slot = 0;
    int length = heap.Length;
    for (;;)
    {
        int left = slot * 2 + 1;
        if (left >= length)
        {
            break;
        }
        int child = left;
        if (left + 1 < length && view_as<float>(heap.Get(left + 1, 0)) < view_as<float>(heap.Get(left, 0)))
        {
            child = left + 1;
        }
        if (view_as<float>(heap.Get(child, 0)) >= view_as<float>(heap.Get(slot, 0)))
        {
            break;
        }
        heap.SwapAt(child, slot);
        slot = child;
    }
    return area;
}
