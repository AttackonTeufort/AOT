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
// Only the mesh lists as include/navfile.inc reads them are used here, so the
// unit test runs this without a map (tests/aot_nav_climb_test.sp).
// Included from nav_climb_cut.inc.

#include <navfile>
#include "nav_heap.inc"

#define AOT_CLIMB_JUMP 70.0
#define AOT_CLIMB_PLANNED 72.0
// Another way counts when it is at most this long, middle to middle.
#define AOT_CLIMB_AROUND 1024.0
// A spawn room as a box: its low corner, then its high one.
#define AOT_CLIMB_ROOM 6

float MidAotClimbSpan(float low1, float high1, float low2, float high2)
{
    float low = low1 > low2 ? low1 : low2;
    float high = high1 < high2 ? high1 : high2;
    return (low + high) * 0.5;
}

// How far a link goes up, where TF2 measures it: from the middle of the edge
// the two areas share to the nearest point of the other one. direction is the
// link's: north (low y), east (high x), south, west.
float GetAotLinkRise(const any[] from, const any[] to, int direction)
{
    float x1;
    float y1;
    float x2;
    float y2;
    if (direction == 0 || direction == 2)
    {
        x1 = MidAotClimbSpan(view_as<float>(from[NavArea_NwX]), view_as<float>(from[NavArea_SeX]), view_as<float>(to[NavArea_NwX]), view_as<float>(to[NavArea_SeX]));
        x2 = x1;
        y1 = view_as<float>(from[direction == 0 ? NavArea_NwY : NavArea_SeY]);
        y2 = view_as<float>(to[direction == 0 ? NavArea_SeY : NavArea_NwY]);
    }
    else
    {
        y1 = MidAotClimbSpan(view_as<float>(from[NavArea_NwY]), view_as<float>(from[NavArea_SeY]), view_as<float>(to[NavArea_NwY]), view_as<float>(to[NavArea_SeY]));
        y2 = y1;
        x1 = view_as<float>(from[direction == 1 ? NavArea_SeX : NavArea_NwX]);
        x2 = view_as<float>(to[direction == 1 ? NavArea_NwX : NavArea_SeX]);
    }
    return GetNavFileRowZ(to, x2, y2) - GetNavFileRowZ(from, x1, y1);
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
// walk: over no link that rises more than its jump, and through no spawn room,
// which can be shut for the robots. -1.0 when there is none of at most
// AOT_CLIMB_AROUND units.
float MeasureAotClimbAround(ArrayList areas, ArrayList links, int from, int to, const float rooms[][AOT_CLIMB_ROOM], int roomCount)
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
            if (link[0] == -1)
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