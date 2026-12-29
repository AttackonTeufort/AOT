// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_NAV_CLIMB_INCLUDED
    #endinput
#endif
#define _AOT_NAV_CLIMB_INCLUDED

// AOT: the ways up of a nav mesh that are too high for a robot's jump.
// TF2's bots plan a way over every link of the mesh that rises less than 72
// units, but their jump ends at about 70. A link between the two takes one
// robot after another to a wall it never gets up: a crate on cp_outpost, 71.5
// to 71.9 units high, held 141 robots in a day (#141).
// A lower one does the same where the map is in the way of the jump: beside a
// ramp of cp_outpost robots hit its side or its underside (#142).
// Only the mesh lists as include/navfile.inc reads them are used here, so the
// unit test runs this without a map (tests/aot_nav_climb_test.sp).
// Included from nav_climb_cut.inc.

#include <navfile>
#include "nav_heap.inc"

#define AOT_CLIMB_JUMP 70.0
#define AOT_CLIMB_PLANNED 72.0
// Up to this a robot walks up without a jump.
#define AOT_CLIMB_STEP 18.0
// Places tried on the edge of a way up: one this often, and how many.
#define AOT_CLIMB_SPACING 12.5
#define AOT_CLIMB_PLACES_MIN 3
#define AOT_CLIMB_PLACES_MAX 9
// Another way counts when it is at most this long, middle to middle.
#define AOT_CLIMB_AROUND 1024.0
// A spawn room as a box: its low corner, then its high one.
#define AOT_CLIMB_ROOM 6

// The edge two linked areas share: from low to high, along x for a link north
// (low y) or south, along y for one east (high x) or west.
void GetAotLinkSpan(const any[] from, const any[] to, int direction, float &low, float &high)
{
    bool alongX = direction == 0 || direction == 2;
    float low1 = view_as<float>(from[alongX ? NavArea_NwX : NavArea_NwY]);
    float low2 = view_as<float>(to[alongX ? NavArea_NwX : NavArea_NwY]);
    float high1 = view_as<float>(from[alongX ? NavArea_SeX : NavArea_SeY]);
    float high2 = view_as<float>(to[alongX ? NavArea_SeX : NavArea_SeY]);
    low = low1 > low2 ? low1 : low2;
    high = high1 < high2 ? high1 : high2;
}

// Where a robot leaves the one area and gets to the other, at this place on
// the edge they share, on the ground of each.
void GetAotLinkEnds(const any[] from, const any[] to, int direction, float place, float start[3], float end[3])
{
    int along = direction == 0 || direction == 2 ? 0 : 1;
    start[along] = place;
    end[along] = place;
    switch (direction)
    {
        case 0:
        {
            start[1] = view_as<float>(from[NavArea_NwY]);
            end[1] = view_as<float>(to[NavArea_SeY]);
        }
        case 1:
        {
            start[0] = view_as<float>(from[NavArea_SeX]);
            end[0] = view_as<float>(to[NavArea_NwX]);
        }
        case 2:
        {
            start[1] = view_as<float>(from[NavArea_SeY]);
            end[1] = view_as<float>(to[NavArea_NwY]);
        }
        default:
        {
            start[0] = view_as<float>(from[NavArea_NwX]);
            end[0] = view_as<float>(to[NavArea_SeX]);
        }
    }
    start[2] = GetNavFileRowZ(from, start[0], start[1]);
    end[2] = GetNavFileRowZ(to, end[0], end[1]);
}

// How far a link goes up, where TF2 measures it: from the middle of the edge
// the two areas share to the nearest point of the other one.
float GetAotLinkRise(const any[] from, const any[] to, int direction)
{
    float low;
    float high;
    float start[3];
    float end[3];
    GetAotLinkSpan(from, to, direction, low, high);
    GetAotLinkEnds(from, to, direction, (low + high) * 0.5, start, end);
    return end[2] - start[2];
}

// How many places of an edge this wide are tried for a jump.
int CountAotClimbPlaces(float width)
{
    int places = RoundToFloor(width / AOT_CLIMB_SPACING) + 1;
    if (places < AOT_CLIMB_PLACES_MIN)
    {
        return AOT_CLIMB_PLACES_MIN;
    }
    return places > AOT_CLIMB_PLACES_MAX ? AOT_CLIMB_PLACES_MAX : places;
}

// A place on the edge, at most this far nearer to its middle.
float NudgeAotClimbPlace(float place, float middle, float nudge)
{
    float left = middle - place;
    if (FloatAbs(left) <= nudge)
    {
        return middle;
    }
    return left > 0.0 ? place + nudge : place - nudge;
}

// A robot has to jump for it and its jump is high enough, so only what stands
// in the way can stop it.
bool IsAotClimbAJump(float rise)
{
    return rise > AOT_CLIMB_STEP && rise <= AOT_CLIMB_JUMP;
}

// TF2 plans a way over it and no robot gets up.
bool IsAotClimbTooHigh(float rise)
{
    return rise > AOT_CLIMB_JUMP && rise < AOT_CLIMB_PLANNED;
}

bool IsAotClimbInRoom(const float point[3], const float rooms[][AOT_CLIMB_ROOM], int count)
{
    for (int room = 0; room < count; room++)
    {
        if (point[0] >= rooms[room][0] && point[0] <= rooms[room][3] && point[1] >= rooms[room][1] && point[1] <= rooms[room][4]
            && point[2] >= rooms[room][2] && point[2] <= rooms[room][5])
        {
            return true;
        }
    }
    return false;
}

// The length of the shortest way from one area to another that a robot can
// walk: over no link that rises more than its jump or is one of walls (rows of
// links with something in the way), and through no spawn room, which can be
// shut for the robots. -1.0 when there is none of at most
// AOT_CLIMB_AROUND units.
float MeasureAotClimbAround(ArrayList areas, ArrayList links, ArrayList walls, int from, int to, const float rooms[][AOT_CLIMB_ROOM], int roomCount)
{
    any row[NavArea_Block];
    any next[NavArea_Block];
    float goal[3];
    float here[3];
    float there[3];
    int link[2];
    char key[16];
    GetNavFileCenter(areas, to, goal);
    StringMap best = new StringMap();
    ArrayList heap = new ArrayList(2);
    IntToString(from, key, sizeof(key));
    best.SetValue(key, 0.0);
    PushAotNavHeap(heap, 0.0, from);
    float found = -1.0;
    while (heap.Length > 0)
    {
        float distance;
        int area = PopAotNavHeap(heap, distance);
        if (area == to)
        {
            found = distance;
            break;
        }
        float known;
        IntToString(area, key, sizeof(key));
        if (best.GetValue(key, known) && distance > known)
        {
            continue;
        }
        areas.GetArray(area, row, NavArea_Block);
        GetNavFileRowCenter(row, here);
        int last = row[NavArea_Link] + row[NavArea_Links];
        for (int index = row[NavArea_Link]; index < last; index++)
        {
            links.GetArray(index, link, 2);
            if (link[0] == -1 || walls.FindValue(index) != -1)
            {
                continue;
            }
            areas.GetArray(link[0], next, NavArea_Block);
            GetNavFileRowCenter(next, there);
            float through = distance + GetVectorDistance(here, there);
            // Straight on from there is already too far.
            if (through + GetVectorDistance(there, goal) > AOT_CLIMB_AROUND || GetAotLinkRise(row, next, link[1]) > AOT_CLIMB_JUMP
                || IsAotClimbInRoom(there, rooms, roomCount))
            {
                continue;
            }
            IntToString(link[0], key, sizeof(key));
            if (!best.GetValue(key, known) || through < known)
            {
                best.SetValue(key, through);
                PushAotNavHeap(heap, through, link[0]);
            }
        }
    }
    delete best;
    delete heap;
    return found;
}