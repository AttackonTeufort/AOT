// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_NEST_PLAN_INCLUDED
    #endinput
#endif
#define _AOT_NEST_PLAN_INCLUDED

// AOT: where the robot Engineers' nests go (engineer_nests.inc makes them).
// The best places are tried first, then the limits give way, because robot
// Engineers with no nest stand still:
//   - near the shortest way to RED's spawns, well away from both teams;
//   - on a map where the mesh has no way through to RED's spawns (a lift, a
//     gap the robots jump, a spawn room off the mesh), on the robots' side of
//     it, toward RED in a straight line;
//   - on a small map, at half and then a quarter of the distances.
// Included from aot.sp.

#define AOT_NEST_SPACING 700.0
#define AOT_NEST_FROM_RED 1200.0
#define AOT_NEST_FROM_BLU 900.0
// How far off the shortest way a nest may be: this share longer, plus a bit.
#define AOT_NEST_DETOUR 1.35
#define AOT_NEST_DETOUR_ADD 300.0
// A nest area must be this wide (from the second try on, as narrow as the
// sentry itself), and its teleporter this far from the sentry.
#define AOT_NEST_WIDTH 64.0
#define AOT_NEST_WIDTH_LEAST 32.0
#define AOT_NEST_TELE_MIN 128.0
#define AOT_NEST_TELE_MAX 420.0
// How many steps back toward BLU the teleporter may be.
#define AOT_NEST_STEPS 4
// TF2 puts an Engineer this far above the nest.
#define AOT_NEST_ARRIVE 10.0
// The limits' share in each try.
#define AOT_NEST_PASSES 3
// Slack for a floor that is not flat, from the second try on.
#define AOT_NEST_LIFT 8.0
#define AOT_NEST_LIFT_ROUGH 20.0

// Why areas got no nest, for the trace of a map with none.
enum
{
    AotNestNo_Narrow,
    AotNestNo_Room,
    AotNestNo_Teleporter,
    AotNestNo_Count
};

int g_AotNestNo[AotNestNo_Count];
// Where on the way from the sentry to the teleporter the Engineer arrives: the
// middle, or the nearest of these places where a robot has room.
float g_AotNestStandAt[] = {0.5, 0.4, 0.6, 0.3, 0.7, 0.2, 0.8, 1.0};
float g_AotNestLift = AOT_NEST_LIFT;
float g_AotNestWidth = AOT_NEST_WIDTH;

// fromRed may be null (no spawn of RED on the mesh) and is replaced when no
// way leads there, or only one with no room for a nest (pl_badwater, where
// the robots drop down to RED's side and few areas lie between).
void PlanAotNests(ArrayList nests, ArrayList areas, ArrayList links, ArrayList fromBlu, ArrayList &fromRed)
{
    if (HasAotNestRoute(fromBlu, fromRed))
    {
        TryAotNestDistances(nests, areas, links, fromBlu, fromRed, true);
    }
    if (nests.Length == 0)
    {
        delete fromRed;
        fromRed = MeasureAotNestsStraight(areas, fromBlu);
        TryAotNestDistances(nests, areas, links, fromBlu, fromRed, false);
    }
}

void TryAotNestDistances(ArrayList nests, ArrayList areas, ArrayList links, ArrayList fromBlu, ArrayList fromRed, bool route)
{
    float share = 1.0;
    for (int pass = 0; pass < AOT_NEST_PASSES && nests.Length == 0; pass++)
    {
        for (int why = 0; why < AotNestNo_Count; why++)
        {
            g_AotNestNo[why] = 0;
        }
        g_AotNestLift = pass == 0 ? AOT_NEST_LIFT : AOT_NEST_LIFT_ROUGH;
        g_AotNestWidth = pass == 0 ? AOT_NEST_WIDTH : AOT_NEST_WIDTH_LEAST;
        int candidates = PickAotNestAreas(nests, areas, links, fromBlu, fromRed, share);
        AotTrace("aot_nest_plan", "route=%d share=%.2f areas=%d candidates=%d nests=%d narrow=%d room=%d teleporter=%d", route, share, areas.Length,
            candidates, nests.Length, g_AotNestNo[AotNestNo_Narrow], g_AotNestNo[AotNestNo_Room], g_AotNestNo[AotNestNo_Teleporter]);
        share *= 0.5;
    }
}

bool HasAotNestRoute(ArrayList fromBlu, ArrayList fromRed)
{
    for (int area = 0; fromRed != null && area < fromBlu.Length; area++)
    {
        if (view_as<float>(fromBlu.Get(area)) + view_as<float>(fromRed.Get(area)) < AOT_NAV_UNREACHED)
        {
            return true;
        }
    }
    return false;
}

// For every area the robots can walk to, the straight line to RED's nearest
// spawn; with no spawn at all, how much nearer the robots' spawn it is than
// the farthest place they can walk to.
ArrayList MeasureAotNestsStraight(ArrayList areas, ArrayList fromBlu)
{
    ArrayList spawns = new ArrayList(3);
    float spot[3];
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (IsAotTeamSpawnInUse(entity, view_as<TFTeam>(GetAotTargetTeam())))
        {
            GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", spot);
            spawns.PushArray(spot, 3);
        }
    }
    float farthest;
    for (int area = 0; area < areas.Length; area++)
    {
        float walk = fromBlu.Get(area);
        farthest = walk < AOT_NAV_UNREACHED && walk > farthest ? walk : farthest;
    }
    ArrayList distances = new ArrayList();
    float center[3];
    for (int area = 0; area < areas.Length; area++)
    {
        float walk = fromBlu.Get(area);
        float nearest = AOT_NAV_UNREACHED;
        if (walk < AOT_NAV_UNREACHED)
        {
            nearest = spawns.Length == 0 ? farthest - walk : nearest;
            GetNavFileCenter(areas, area, center);
            for (int index = 0; index < spawns.Length; index++)
            {
                spawns.GetArray(index, spot, 3);
                float gap = GetVectorDistance(center, spot);
                nearest = gap < nearest ? gap : nearest;
            }
        }
        distances.Push(nearest);
    }
    delete spawns;
    return distances;
}

// How many areas were close enough to the way; share scales the distances.
int PickAotNestAreas(ArrayList nests, ArrayList areas, ArrayList links, ArrayList fromBlu, ArrayList fromRed, float share)
{
    float shortest = AOT_NAV_UNREACHED;
    for (int area = 0; area < areas.Length; area++)
    {
        float way = view_as<float>(fromBlu.Get(area)) + view_as<float>(fromRed.Get(area));
        shortest = way < shortest ? way : shortest;
    }
    if (shortest >= AOT_NAV_UNREACHED)
    {
        return 0;
    }
    // Candidates sorted by how far off the shortest way they are.
    ArrayList candidates = new ArrayList(2);
    float candidate[2];
    for (int area = 0; area < areas.Length; area++)
    {
        float blu = fromBlu.Get(area);
        float red = fromRed.Get(area);
        if (red < AOT_NEST_FROM_RED * share || blu < AOT_NEST_FROM_BLU * share || blu + red > (shortest * AOT_NEST_DETOUR + AOT_NEST_DETOUR_ADD) / share)
        {
            continue;
        }
        candidate[0] = blu + red;
        candidate[1] = view_as<float>(area);
        candidates.PushArray(candidate, 2);
    }
    candidates.SortCustom(SortAotNestCandidates);
    float nest[AotNest_Block];
    for (int index = 0; index < candidates.Length && nests.Length < AOT_NEST_LIMIT; index++)
    {
        int area = view_as<int>(candidates.Get(index, 1));
        if (PlanAotNestAt(areas, links, fromBlu, fromRed, area, nest) && !IsAotNestNear(nests, nest))
        {
            nests.PushArray(nest, AotNest_Block);
        }
    }
    int count = candidates.Length;
    delete candidates;
    return count;
}

// A nest with its sentry on this area. False when the area cannot hold one.
bool PlanAotNestAt(ArrayList areas, ArrayList links, ArrayList fromBlu, ArrayList fromRed, int area, float nest[AotNest_Block])
{
    if ((areas.Get(area, NavArea_Flags) & AOT_EXIT_NAV_AVOID) || GetNavFileWidth(areas, area) < g_AotNestWidth)
    {
        g_AotNestNo[AotNestNo_Narrow]++;
        return false;
    }
    float sentry[3];
    GetNavFileCenter(areas, area, sentry);
    if (!IsAotNestSpotFree(sentry))
    {
        g_AotNestNo[AotNestNo_Room]++;
        return false;
    }
    float tele[3];
    float stand[3];
    if (!FindAotNestTeleporter(areas, links, fromBlu, fromRed, area, sentry, tele, stand))
    {
        g_AotNestNo[AotNestNo_Teleporter]++;
        return false;
    }
    // The sentry faces a few steps along the way to RED.
    int ahead = area;
    for (int step = 0; step < 6; step++)
    {
        int next = NextAotNavStep(areas, links, fromRed, ahead);
        if (next == -1)
        {
            break;
        }
        ahead = next;
    }
    float facing[3];
    GetNavFileCenter(areas, ahead, facing);
    if (ahead == area)
    {
        MakeVectorFromPoints(tele, sentry, facing);
        AddVectors(sentry, facing, facing);
    }
    for (int axis = 0; axis < 3; axis++)
    {
        nest[AotNest_SentryX + axis] = sentry[axis];
        nest[AotNest_TeleX + axis] = tele[axis];
        nest[AotNest_StandX + axis] = stand[axis];
    }
    nest[AotNest_Yaw] = RadToDeg(ArcTangent2(facing[1] - sentry[1], facing[0] - sentry[0]));
    return true;
}

// The teleporter: a few steps back toward BLU. On wide areas the next middle
// is too far off, so it goes part of the way there.
bool FindAotNestTeleporter(ArrayList areas, ArrayList links, ArrayList fromBlu, ArrayList fromRed, int area, const float sentry[3], float tele[3],
    float stand[3])
{
    // The areas from the sentry's to the teleporter's.
    int way[AOT_NEST_STEPS + 1];
    way[0] = area;
    int back = area;
    for (int step = 0; step < AOT_NEST_STEPS; step++)
    {
        int from = back;
        back = NextAotNavStep(areas, links, fromBlu, back);
        if (back == -1)
        {
            return false;
        }
        way[step + 1] = back;
        GetNavFileCenter(areas, back, tele);
        float apart = GetVectorDistance(sentry, tele);
        bool far = apart > AOT_NEST_TELE_MAX;
        if (far)
        {
            float part = (AOT_NEST_TELE_MAX - 60.0) / apart;
            tele[0] = sentry[0] + (tele[0] - sentry[0]) * part;
            tele[1] = sentry[1] + (tele[1] - sentry[1]) * part;
            int under = IsAotNavAreaOver(areas, back, tele) ? back : (IsAotNavAreaOver(areas, from, tele) ? from : -1);
            if (under == -1)
            {
                return false;
            }
            tele[2] = GetNavFileZ(areas, under, tele[0], tele[1]);
        }
        // Robots leaving the teleporter must have a way on to RED too.
        if ((far || apart >= AOT_NEST_TELE_MIN) && view_as<float>(fromRed.Get(back)) < AOT_NAV_UNREACHED
            && !(areas.Get(back, NavArea_Flags) & AOT_EXIT_NAV_AVOID) && IsAotNestSpotFree(tele)
            && FindAotNestStand(areas, way, step + 2, sentry, tele, stand))
        {
            return true;
        }
        if (far)
        {
            return false;
        }
    }
    return false;
}

// Where the Engineer arrives, between its sentry and its teleporter. The
// straight line can cut a corner (koth_slime), so the place must be on one of
// the areas from the one to the other, with room for a robot.
bool FindAotNestStand(ArrayList areas, const int[] way, int ways, const float sentry[3], const float tele[3], float stand[3])
{
    float point[3];
    for (int place = 0; place < sizeof(g_AotNestStandAt); place++)
    {
        SubtractVectors(tele, sentry, point);
        ScaleVector(point, g_AotNestStandAt[place]);
        AddVectors(sentry, point, point);
        for (int index = 0; index < ways; index++)
        {
            if (!IsAotNavAreaOver(areas, way[index], point))
            {
                continue;
            }
            point[2] = GetNavFileZ(areas, way[index], point[0], point[1]);
            if (FindAotNestRoom(point, stand) && !IsAotInRespawnRoom(stand))
            {
                return true;
            }
        }
    }
    return false;
}

// Room for an Engineer where TF2 puts it, just above the ground; on a slope
// the ground is found from above.
bool FindAotNestRoom(const float point[3], float stand[3])
{
    float above[3];
    above = point;
    above[2] += AOT_NEST_ARRIVE;
    if (HasAotRobotRoomAt(-1, above, 1.0, 0.0))
    {
        stand = point;
        return true;
    }
    if (!FindAotRobotStandAt(-1, point, 1.0, 0.0, stand))
    {
        return false;
    }
    above = stand;
    above[2] += AOT_NEST_ARRIVE;
    return HasAotRobotRoomAt(-1, above, 1.0, 0.0);
}

bool IsAotNavAreaOver(ArrayList areas, int area, const float point[3])
{
    return point[0] >= GetNavFileFloat(areas, area, NavArea_NwX) && point[0] <= GetNavFileFloat(areas, area, NavArea_SeX)
        && point[1] >= GetNavFileFloat(areas, area, NavArea_NwY) && point[1] <= GetNavFileFloat(areas, area, NavArea_SeY);
}

// The linked area with the smallest distance in this list, when it is smaller
// than this area's; else -1.
int NextAotNavStep(ArrayList areas, ArrayList links, ArrayList distances, int area)
{
    float best = distances.Get(area);
    int next = -1;
    int first = areas.Get(area, NavArea_Link);
    int last = first + areas.Get(area, NavArea_Links);
    for (int link = first; link < last; link++)
    {
        int other = links.Get(link, 0);
        if (other != -1 && view_as<float>(distances.Get(other)) < best)
        {
            best = distances.Get(other);
            next = other;
        }
    }
    return next;
}

// Room for a sentry: no wall or ceiling, and not in a spawn room.
bool IsAotNestSpotFree(const float point[3])
{
    float start[3];
    start[0] = point[0];
    start[1] = point[1];
    start[2] = point[2] + g_AotNestLift;
    if (IsAotInRespawnRoom(start))
    {
        return false;
    }
    float mins[3] = {-28.0, -28.0, 0.0};
    float maxs[3] = {28.0, 28.0, 72.0};
    TR_TraceHullFilter(start, start, mins, maxs, MASK_PLAYERSOLID_BRUSHONLY, TraceAotNestWorld);
    return !TR_DidHit();
}

public bool TraceAotNestWorld(int entity, int contentsMask)
{
    return entity == 0;
}

bool IsAotNestNear(ArrayList nests, const float nest[AotNest_Block])
{
    float other[AotNest_Block];
    for (int index = 0; index < nests.Length; index++)
    {
        nests.GetArray(index, other, AotNest_Block);
        float dx = other[AotNest_SentryX] - nest[AotNest_SentryX];
        float dy = other[AotNest_SentryY] - nest[AotNest_SentryY];
        float dz = other[AotNest_SentryZ] - nest[AotNest_SentryZ];
        if (dx * dx + dy * dy + dz * dz < AOT_NEST_SPACING * AOT_NEST_SPACING)
        {
            return true;
        }
    }
    return false;
}

public int SortAotNestCandidates(int index1, int index2, Handle array, Handle hndl)
{
    ArrayList list = view_as<ArrayList>(array);
    float first = list.Get(index1, 0);
    float second = list.Get(index2, 0);
    return first < second ? -1 : (first > second ? 1 : 0);
}
