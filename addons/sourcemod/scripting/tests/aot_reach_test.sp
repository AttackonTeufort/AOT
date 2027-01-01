// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Unit test of the robots' way search (#204): the spot of the mesh nearest to a
// goal (aot/mesh_boxes.inc) against a plain look at every area, and how much of
// the search goes into a frame (aot/reach_pace.inc). Not part of the release:
// CI compiles it, and tools/host-check.ts loads it on the test server, where it
// runs every case once as it loads and prints
//   [UNITTEST] reach cases=<run> failed=<failed>
// after one line for each case that failed:
//   [UNITTEST] reach FAIL <case>: got <value>, want <value>
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include "../aot/mesh_boxes.inc"
#include "../aot/reach_pace.inc"

public Plugin myinfo =
{
    name = "AOT way search unit test",
    author = "Attack on Teufort contributors",
    description = "Checks where AOT puts a goal on the mesh and how far it searches in a frame",
    version = "1.0",
    url = "https://github.com/AttackonTeufort/AOT"
};

// The mesh of the test: more areas than two rows of boxes hold.
#define MESH_SIDE 12

int g_Cases;
int g_Failed;

void Expect(const char[] name, int got, int want)
{
    g_Cases++;
    if (got != want)
    {
        g_Failed++;
        PrintToServer("[UNITTEST] reach FAIL %s: got %d, want %d", name, got, want);
    }
}

int Tenths(float value)
{
    return RoundToNearest(value * 10.0);
}

void AddArea(ArrayList areas, float x1, float y1, float x2, float y2, float nw, float ne, float se, float sw)
{
    any row[NavArea_Block];
    row[NavArea_Id] = areas.Length + 1;
    row[NavArea_NwX] = x1;
    row[NavArea_NwY] = y1;
    row[NavArea_SeX] = x2;
    row[NavArea_SeY] = y2;
    row[NavArea_NwZ] = nw;
    row[NavArea_NeZ] = ne;
    row[NavArea_SeZ] = se;
    row[NavArea_SwZ] = sw;
    areas.PushArray(row, NavArea_Block);
}

// What mesh_boxes.inc must answer: the nearest spot by a look at every area.
float FindPlainSpot(ArrayList areas, const float point[3], float spot[3])
{
    float nearest = -1.0;
    float on[3];
    for (int area = 0; area < areas.Length; area++)
    {
        on[0] = ClampAotFloat(point[0], areas.Get(area, NavArea_NwX), areas.Get(area, NavArea_SeX));
        on[1] = ClampAotFloat(point[1], areas.Get(area, NavArea_NwY), areas.Get(area, NavArea_SeY));
        on[2] = GetNavFileZ(areas, area, on[0], on[1]);
        float distance = GetVectorDistance(on, point);
        if (nearest < 0.0 || distance < nearest)
        {
            nearest = distance;
            spot = on;
        }
    }
    return nearest;
}

void ExpectSpot(const char[] name, ArrayList boxes, ArrayList areas, float x, float y, float z)
{
    float point[3];
    point[0] = x;
    point[1] = y;
    point[2] = z;
    float got[3];
    float want[3];
    char label[64];
    Expect(name, Tenths(FindAotMeshSpot(boxes, areas.Length, point, got)), Tenths(FindPlainSpot(areas, point, want)));
    for (int axis = 0; axis < 3; axis++)
    {
        FormatEx(label, sizeof(label), "%s, axis %d", name, axis);
        Expect(label, Tenths(got[axis]), Tenths(want[axis]));
    }
}

void TestMesh()
{
    float point[3];
    float spot[3];
    ArrayList areas = new ArrayList(NavArea_Block);
    ArrayList boxes = PackAotMeshBoxes(areas);
    Expect("no mesh", Tenths(FindAotMeshSpot(boxes, 0, point, spot)), -10);
    delete boxes;

    // Areas of 100 by 100 with gaps of 20, each with a slope of its own.
    for (int place = 0; place < MESH_SIDE * MESH_SIDE; place++)
    {
        float x = float(place % MESH_SIDE) * 120.0;
        float y = float(place / MESH_SIDE) * 120.0;
        float z = float((place * 37) % 90);
        AddArea(areas, x, y, x + 100.0, y + 100.0, z, z + 11.0, z + 40.0, z - 23.0);
    }
    // A bridge over the last ones, and an area with no width.
    AddArea(areas, 1200.0, 1200.0, 1420.0, 1420.0, 400.0, 400.0, 400.0, 400.0);
    AddArea(areas, -300.0, 0.0, -300.0, 100.0, 5.0, 5.0, 25.0, 25.0);
    boxes = PackAotMeshBoxes(areas);
    Expect("rows of boxes", boxes.Length, 3);

    point[0] = 50.0;
    point[1] = 50.0;
    point[2] = 7.0;
    Expect("on the first area", Tenths(FindAotMeshSpot(boxes, areas.Length, point, spot)), 0);
    ExpectSpot("over the first area", boxes, areas, 50.0, 50.0, 90.0);
    ExpectSpot("in a gap", boxes, areas, 110.0, 350.0, 20.0);
    ExpectSpot("where four areas meet", boxes, areas, 709.0, 712.0, 33.0);
    ExpectSpot("outside", boxes, areas, 3000.0, -800.0, 50.0);
    ExpectSpot("under the bridge", boxes, areas, 1300.0, 1300.0, 90.0);
    ExpectSpot("just under the bridge", boxes, areas, 1300.0, 1300.0, 380.0);
    ExpectSpot("beside the area with no width", boxes, areas, -310.0, 50.0, 0.0);
    for (int place = 0; place < 40; place++)
    {
        char name[32];
        FormatEx(name, sizeof(name), "place %d", place);
        ExpectSpot(name, boxes, areas, float((place * 211) % 1700) - 150.0, float((place * 397) % 1700) - 150.0, float((place * 53) % 450) - 40.0);
    }
    delete boxes;

    // Exactly one full row.
    areas.Resize(AOT_MESH_PACK);
    boxes = PackAotMeshBoxes(areas);
    Expect("one full row", boxes.Length, 1);
    ExpectSpot("the last of a full row", boxes, areas, 430.0, 690.0, 0.0);
    delete boxes;
    delete areas;
}

void TestPace()
{
    Expect("as long as meant", GetAotReachPace(30, AOT_REACH_TIME * 1.001), 29);
    Expect("twice as long", GetAotReachPace(40, AOT_REACH_TIME * 2.001), 19);
    Expect("a very slow frame", GetAotReachPace(30, 0.005), AOT_REACH_AREAS_MIN);
    Expect("a fast frame", GetAotReachPace(30, AOT_REACH_TIME / 10.0), 30 + AOT_REACH_AREAS_UP);
    Expect("a little faster", GetAotReachPace(30, AOT_REACH_TIME / 1.05), 31);
    Expect("no time at all", GetAotReachPace(30, 0.0), 30 + AOT_REACH_AREAS_UP);
    Expect("the most", GetAotReachPace(AOT_REACH_AREAS_MAX, 0.00001), AOT_REACH_AREAS_MAX);
    Expect("up from the least", GetAotReachPace(AOT_REACH_AREAS_MIN, 0.00001), AOT_REACH_AREAS_MIN + AOT_REACH_AREAS_UP);

    // Areas of 27 microseconds, as 1.5.27 measured them: it settles under the
    // time that is meant, from the count of the first frame.
    int areas = AOT_REACH_AREAS;
    for (int frame = 0; frame < 10; frame++)
    {
        areas = GetAotReachPace(areas, float(areas) * 0.000027);
    }
    Expect("areas that cost 27 microseconds", areas, 14);
}

public void OnPluginStart()
{
    TestMesh();
    TestPace();
    PrintToServer("[UNITTEST] reach cases=%d failed=%d", g_Cases, g_Failed);
    LogMessage("[UNITTEST] reach cases=%d failed=%d", g_Cases, g_Failed);
}
