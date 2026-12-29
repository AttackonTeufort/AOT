// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Unit test of the ways up that are too high for a robot's jump
// (aot/nav_climb.inc), with the crate of cp_outpost (#141). Not part of the
// release: CI compiles it, and tools/host-check.ts loads it on the test
// server, where it runs every case once as it loads and prints
//   [UNITTEST] nav_climb cases=<run> failed=<failed>
// after one line for each case that failed:
//   [UNITTEST] nav_climb FAIL <case>: got <value>, want <value>
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include "../aot/nav_climb.inc"

public Plugin myinfo =
{
    name = "AOT nav climb unit test",
    author = "Attack on Teufort contributors",
    description = "Checks which ways up AOT closes to robots",
    version = "1.0",
    url = "https://github.com/AttackonTeufort/AOT"
};

#define NORTH 0
#define EAST 1
#define SOUTH 2
#define WEST 3

int g_Cases;
int g_Failed;

void Expect(const char[] name, int got, int want)
{
    g_Cases++;
    if (got != want)
    {
        g_Failed++;
        PrintToServer("[UNITTEST] nav_climb FAIL %s: got %d, want %d", name, got, want);
    }
}

// An area by its corners: x and y from the north-west to the south-east one.
void MakeArea(any row[NavArea_Block], float x1, float y1, float x2, float y2, float nw, float ne, float se, float sw)
{
    row[NavArea_NwX] = x1;
    row[NavArea_NwY] = y1;
    row[NavArea_SeX] = x2;
    row[NavArea_SeY] = y2;
    row[NavArea_NwZ] = nw;
    row[NavArea_NeZ] = ne;
    row[NavArea_SeZ] = se;
    row[NavArea_SwZ] = sw;
}

// A flat area of 100 by 100 units, put on the list.
void AddFlat(ArrayList areas, float x, float y, float z)
{
    any row[NavArea_Block];
    MakeArea(row, x, y, x + 100.0, y + 100.0, z, z, z, z);
    areas.PushArray(row, NavArea_Block);
}

// The links of an area, added in the order of the areas.
void AddLink(ArrayList areas, ArrayList links, int from, int to, int direction)
{
    int link[2];
    link[0] = to;
    link[1] = direction;
    int at = links.PushArray(link, 2);
    if (areas.Get(from, NavArea_Links) == 0)
    {
        areas.Set(from, at, NavArea_Link);
    }
    areas.Set(from, areas.Get(from, NavArea_Links) + 1, NavArea_Links);
}

int Hundredths(float value)
{
    return RoundToNearest(value * 100.0);
}

public void OnPluginStart()
{
    // cp_outpost: the floor south of the crate, the crate, the floor west of it.
    any floor[NavArea_Block];
    any crate[NavArea_Block];
    any west[NavArea_Block];
    MakeArea(floor, -2225.0, -1775.0, -2175.0, -1675.0, 113.965, 113.720, 91.850, 91.929);
    MakeArea(crate, -2200.0, -1850.0, -2150.0, -1800.0, 185.656, 185.656, 185.656, 185.656);
    MakeArea(west, -2425.0, -1900.0, -2225.0, -1675.0, 125.671, 125.324, 91.929, 92.745);
    Expect("up the crate, north", Hundredths(GetAotLinkRise(floor, crate, NORTH)), 7187);
    Expect("up the crate, east", Hundredths(GetAotLinkRise(west, crate, EAST)), 7146);
    Expect("down the crate, south", Hundredths(GetAotLinkRise(crate, floor, SOUTH)), -7187);
    Expect("down the crate, west", Hundredths(GetAotLinkRise(crate, west, WEST)), -7146);

    Expect("a jump gets up 70", IsAotClimbTooHigh(70.0), false);
    Expect("not 70.5", IsAotClimbTooHigh(70.5), true);
    Expect("not 71.9", IsAotClimbTooHigh(71.9), true);
    Expect("TF2 plans no way up 72", IsAotClimbTooHigh(72.0), false);
    Expect("a way down", IsAotClimbTooHigh(-71.0), false);

    // cp_outpost, beside the ramp (#142): the ground and the platform north of it.
    Expect("a step is no jump", IsAotClimbAJump(18.0), false);
    Expect("a jump of 52", IsAotClimbAJump(52.0), true);
    Expect("a jump of 70", IsAotClimbAJump(70.0), true);
    Expect("too high is no jump", IsAotClimbAJump(70.5), false);
    float low;
    float high;
    float start[3];
    float end[3];
    GetAotLinkSpan(floor, crate, NORTH, low, high);
    Expect("the edge north, low", Hundredths(low), -220000);
    Expect("the edge north, high", Hundredths(high), -217500);
    GetAotLinkEnds(floor, crate, NORTH, low, start, end);
    Expect("north from y", Hundredths(start[1]), -177500);
    Expect("north to y", Hundredths(end[1]), -180000);
    Expect("north to z", Hundredths(end[2]), 18566);
    GetAotLinkSpan(west, crate, EAST, low, high);
    Expect("the edge east, low", Hundredths(low), -185000);
    Expect("the edge east, high", Hundredths(high), -180000);
    GetAotLinkEnds(west, crate, EAST, high, start, end);
    Expect("east from x", Hundredths(start[0]), -222500);
    Expect("east to x", Hundredths(end[0]), -220000);
    Expect("east at y", Hundredths(end[1]), -180000);
    Expect("places on a narrow edge", CountAotClimbPlaces(5.0), 3);
    Expect("places on an edge of 50", CountAotClimbPlaces(50.0), 5);
    Expect("places on a wide edge", CountAotClimbPlaces(800.0), 9);
    Expect("nudged up", Hundredths(NudgeAotClimbPlace(0.0, 50.0, 8.0)), 800);
    Expect("nudged down", Hundredths(NudgeAotClimbPlace(100.0, 50.0, 8.0)), 9200);
    Expect("nudged to the middle", Hundredths(NudgeAotClimbPlace(46.0, 50.0, 8.0)), 5000);

    // From 0 up to 1 is 71 units. Around: 0, 2 (35 up), 3 (71 up), 1.
    ArrayList areas = new ArrayList(NavArea_Block);
    ArrayList links = new ArrayList(2);
    ArrayList walls = new ArrayList();
    float rooms[1][AOT_CLIMB_ROOM];
    AddFlat(areas, 0.0, 0.0, 0.0);
    AddFlat(areas, 100.0, 0.0, 71.0);
    AddFlat(areas, 0.0, 100.0, 35.0);
    AddFlat(areas, 100.0, 100.0, 71.0);
    AddLink(areas, links, 0, 1, EAST);
    AddLink(areas, links, 0, 2, SOUTH);
    Expect("no way around", RoundToNearest(MeasureAotClimbAround(areas, links, walls, 0, 1, rooms, 0)), -1);
    AddLink(areas, links, 2, 3, EAST);
    AddLink(areas, links, 3, 1, NORTH);
    Expect("a way around", RoundToNearest(MeasureAotClimbAround(areas, links, walls, 0, 1, rooms, 0)), 312);
    Expect("no way back", RoundToNearest(MeasureAotClimbAround(areas, links, walls, 1, 0, rooms, 0)), -1);

    // Something in the way of a link on the way around.
    walls.Push(2);
    Expect("a wall on the way around", RoundToNearest(MeasureAotClimbAround(areas, links, walls, 0, 1, rooms, 0)), -1);
    walls.Set(0, 0);
    Expect("the wall is the way itself", RoundToNearest(MeasureAotClimbAround(areas, links, walls, 0, 1, rooms, 0)), 312);
    walls.Clear();

    // Through a spawn room is no way around; one floor up is another place.
    float room[AOT_CLIMB_ROOM] = {0.0, 100.0, 0.0, 100.0, 200.0, 100.0};
    for (int side = 0; side < AOT_CLIMB_ROOM; side++)
    {
        rooms[0][side] = room[side];
    }
    Expect("through a spawn room", RoundToNearest(MeasureAotClimbAround(areas, links, walls, 0, 1, rooms, 1)), -1);
    rooms[0][2] = 200.0;
    rooms[0][5] = 300.0;
    Expect("under a spawn room", RoundToNearest(MeasureAotClimbAround(areas, links, walls, 0, 1, rooms, 1)), 312);

    // A way around that has a wall of its own is none.
    areas.Set(2, 0.0, NavArea_NwZ);
    areas.Set(2, 0.0, NavArea_NeZ);
    areas.Set(2, 0.0, NavArea_SeZ);
    areas.Set(2, 0.0, NavArea_SwZ);
    Expect("another wall on the way", RoundToNearest(MeasureAotClimbAround(areas, links, walls, 0, 1, rooms, 0)), -1);
    delete areas;
    delete links;

    // Too far around: a row of areas out and back.
    areas = new ArrayList(NavArea_Block);
    links = new ArrayList(2);
    AddFlat(areas, 0.0, 0.0, 0.0);
    AddFlat(areas, 100.0, 0.0, 71.0);
    AddFlat(areas, 0.0, 600.0, 35.0);
    AddLink(areas, links, 0, 1, EAST);
    AddLink(areas, links, 0, 2, SOUTH);
    AddLink(areas, links, 2, 1, NORTH);
    Expect("too far around", RoundToNearest(MeasureAotClimbAround(areas, links, walls, 0, 1, rooms, 0)), -1);
    delete areas;
    delete links;

    delete walls;
    PrintToServer("[UNITTEST] nav_climb cases=%d failed=%d", g_Cases, g_Failed);
    LogMessage("[UNITTEST] nav_climb cases=%d failed=%d", g_Cases, g_Failed);
}