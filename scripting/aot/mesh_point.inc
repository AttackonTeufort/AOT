// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MESH_POINT_INCLUDED
    #endinput
#endif
#define _AOT_MESH_POINT_INCLUDED

// AOT: a goal for the robots where they can stand: outside every spawn room,
// and on the nav mesh. The mesh is the file's (stuck_exits.inc), its corners
// packed for a fast look (mesh_boxes.inc). Included from aot.sp, after
// nav_climb_cut.inc.

// The nearest place on the mesh outside every spawn room, in place of a point
// inside one. A robot can't walk into the defenders' spawn room, so with the
// marker in there every robot of rd_asteroid stood still.
void MoveAotPointOutOfSpawn(float point[3])
{
    PrepareAotExits();
    if (!IsAotInRespawnRoom(point) || !LoadAotExitNav())
    {
        return;
    }
    // The rooms once, not for each area.
    float rooms[AOT_CLIMB_ROOMS][AOT_CLIMB_ROOM];
    int count = ReadAotClimbRooms(rooms);
    static any pack[AOT_MESH_ROW];
    any row[NavArea_Block];
    float center[3];
    float best[3];
    float nearest = -1.0;
    for (int area = 0; area < g_AotExitNav.Length; area++)
    {
        if (area % AOT_MESH_PACK == 0)
        {
            g_AotMeshBoxes.GetArray(area / AOT_MESH_PACK, pack, AOT_MESH_ROW);
        }
        ReadAotMeshBox(pack, area, row);
        if (GetNavFileRowWidth(row) < AOT_EXIT_NAV_WIDTH)
        {
            continue;
        }
        GetNavFileRowCenter(row, center);
        float distance = GetVectorDistance(center, point);
        if ((nearest >= 0.0 && distance >= nearest) || IsAotClimbInRoom(center, rooms, count)
            // A map with more rooms than fit in the list.
            || (count == AOT_CLIMB_ROOMS && IsAotInRespawnRoom(center)))
        {
            continue;
        }
        nearest = distance;
        best = center;
    }
    if (nearest >= 0.0)
    {
        point = best;
    }
}

// The middle of a point can be a thing nobody stands on, with no mesh around it.
// TF2's robots then find no way to it, and all of them stood still
// (koth_overcast_final, whose mesh starts 150 units from the middle). Such a
// place moves to the nearest edge of the mesh.
#define AOT_MESH_OFF 72.0

void MoveAotPointOntoMesh(float point[3])
{
    PrepareAotExits();
    if (!LoadAotExitNav())
    {
        return;
    }
    float best[3];
    float nearest = FindAotMeshSpot(g_AotMeshBoxes, g_AotExitNav.Length, point, best);
    if (nearest > AOT_MESH_OFF)
    {
        AotTrace("robot_goal_mesh", "off=%.0f x=%.0f y=%.0f z=%.0f", nearest, best[0], best[1], best[2]);
        point = best;
        point[2] += 8.0;
    }
}
