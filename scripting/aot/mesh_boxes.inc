// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MESH_BOXES_INCLUDED
    #endinput
#endif
#define _AOT_MESH_BOXES_INCLUDED

// AOT: the spot of the nav mesh nearest to a point, fast enough for a tick.
// A look at every area with five list calls for each took 2 ms on cp_badlands,
// for each marker every ten seconds (#204). Here the corners of many areas are
// one row of a list, so a look takes one call for AOT_MESH_PACK of them.
// Only what has no game in it is here, for the unit test
// (tests/aot_reach_test.sp).

#include <navfile>

// Areas in a row, and the cells of each: NavArea_NwX to NavArea_SwZ.
#define AOT_MESH_PACK 64
#define AOT_MESH_BOX 8
// The cells of one row.
#define AOT_MESH_ROW 512

// The corners of every area of a mesh (navfile.inc), AOT_MESH_PACK to a row.
ArrayList PackAotMeshBoxes(ArrayList areas)
{
    ArrayList boxes = new ArrayList(AOT_MESH_ROW);
    any row[NavArea_Block];
    static any pack[AOT_MESH_ROW];
    for (int area = 0; area < areas.Length; area++)
    {
        int place = area % AOT_MESH_PACK;
        areas.GetArray(area, row, NavArea_Block);
        for (int cell = 0; cell < AOT_MESH_BOX; cell++)
        {
            pack[place * AOT_MESH_BOX + cell] = row[NavArea_NwX + cell];
        }
        if (place == AOT_MESH_PACK - 1 || area == areas.Length - 1)
        {
            boxes.PushArray(pack, AOT_MESH_ROW);
        }
    }
    return boxes;
}

// An area out of a row of boxes, as a row of navfile.inc with its corners only.
void ReadAotMeshBox(const any[] pack, int area, any row[NavArea_Block])
{
    int at = (area % AOT_MESH_PACK) * AOT_MESH_BOX;
    for (int cell = 0; cell < AOT_MESH_BOX; cell++)
    {
        row[NavArea_NwX + cell] = pack[at + cell];
    }
}

// The spot of the mesh nearest to a point, and how far it is; -1.0 for no mesh.
float FindAotMeshSpot(ArrayList boxes, int areas, const float point[3], float spot[3])
{
    static any pack[AOT_MESH_ROW];
    any row[NavArea_Block];
    float px = point[0];
    float py = point[1];
    float pz = point[2];
    // Squared, as nothing but the order counts until the end.
    float nearest = -1.0;
    for (int area = 0; area < areas; area++)
    {
        if (area % AOT_MESH_PACK == 0)
        {
            boxes.GetArray(area / AOT_MESH_PACK, pack, AOT_MESH_ROW);
        }
        int at = (area % AOT_MESH_PACK) * AOT_MESH_BOX - NavArea_NwX;
        float x = ClampAotFloat(px, view_as<float>(pack[at + NavArea_NwX]), view_as<float>(pack[at + NavArea_SeX]));
        float y = ClampAotFloat(py, view_as<float>(pack[at + NavArea_NwY]), view_as<float>(pack[at + NavArea_SeY]));
        float away = (x - px) * (x - px) + (y - py) * (y - py);
        // Too far on the map already: its height does not matter.
        if (nearest >= 0.0 && away >= nearest)
        {
            continue;
        }
        ReadAotMeshBox(pack, area, row);
        float z = GetNavFileRowZ(row, x, y);
        away += (z - pz) * (z - pz);
        if (nearest < 0.0 || away < nearest)
        {
            nearest = away;
            spot[0] = x;
            spot[1] = y;
            spot[2] = z;
        }
    }
    return nearest < 0.0 ? -1.0 : SquareRoot(nearest);
}

float ClampAotFloat(float value, float low, float high)
{
    return value < low ? low : (value > high ? high : value);
}
