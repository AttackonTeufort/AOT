// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_TANK_SIZE_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_TANK_SIZE_INCLUDED

// The AOT host check: how big a Tank is, and where on its way it goes through
// a wall or a ceiling (github.com/AttackonTeufort/AOT/issues/30). At each node
// of its track it looks to both sides and up, as far as the Tank reaches there,
// once at the size it has and once at TF2's own:
//   [HOSTCHECK] TANKSIZE map=<map> when=<spawn|hurt> scale=<share of TF2's
//               size> long=<units> wide=<units> high=<units> parts=<treads and
//               bomb at the same scale>/<all> nodes=<of its track>
//               through=<nodes where it is in a wall or ceiling>
//               through_full=<the same at TF2's size>
// Included from tank.inc.

#define TANK_SIZE_NODES 200

bool TankWorldOnly(int entity, int mask)
{
    return entity == 0;
}

bool IsTankInWall(const float from[3], const float to[3])
{
    TR_TraceRayFilter(from, to, MASK_SOLID, RayType_EndPoint, TankWorldOnly);
    return TR_DidHit() || TR_StartSolid();
}

// Nodes where a Tank this wide and high is in a wall or ceiling.
int CountTankWalls(const int[] nodes, int count, float wide, float high)
{
    int through;
    for (int index = 0; index + 1 < count; index++)
    {
        float at[3];
        float next[3];
        float way[3];
        float right[3];
        float up[3];
        GetEntPropVector(nodes[index], Prop_Data, "m_vecAbsOrigin", at);
        GetEntPropVector(nodes[index + 1], Prop_Data, "m_vecAbsOrigin", next);
        MakeVectorFromPoints(at, next, way);
        GetVectorAngles(way, way);
        GetAngleVectors(way, NULL_VECTOR, right, NULL_VECTOR);
        at[2] += 24.0;
        up = at;
        up[2] += high - 24.0;
        bool hit = IsTankInWall(at, up);
        at[2] += high * 0.5 - 24.0 > 0.0 ? high * 0.5 - 24.0 : 0.0;
        for (int side = -1; side <= 1 && !hit; side += 2)
        {
            float edge[3];
            edge = at;
            edge[0] += right[0] * wide * 0.5 * side;
            edge[1] += right[1] * wide * 0.5 * side;
            hit = IsTankInWall(at, edge);
        }
        through += hit ? 1 : 0;
    }
    return through;
}

void PrintTankSize(int tank, const char[] when)
{
    char map[PLATFORM_MAX_PATH];
    char name[64];
    int nodes[TANK_SIZE_NODES];
    int count;
    GetCurrentMap(map, sizeof(map));
    for (int index = 0; index < TANK_SIZE_NODES; index++)
    {
        FormatEx(name, sizeof(name), "aot_tank_path_%d", index + 1);
        int node = FindTankNamed("path_track", name);
        if (node == -1)
        {
            break;
        }
        nodes[count++] = node;
    }
    float mins[3];
    float maxs[3];
    GetEntPropVector(tank, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(tank, Prop_Send, "m_vecMaxs", maxs);
    float scale = GetEntPropFloat(tank, Prop_Send, "m_flModelScale");
    float x = maxs[0] - mins[0];
    float y = maxs[1] - mins[1];
    float wide = x > y ? y : x;
    float high = maxs[2] - mins[2];
    int parts;
    int sized;
    int part = -1;
    while ((part = FindEntityByClassname(part, "prop_dynamic*")) != -1)
    {
        if (GetEntPropEnt(part, Prop_Send, "moveparent") == tank)
        {
            parts++;
            sized += FloatAbs(GetEntPropFloat(part, Prop_Send, "m_flModelScale") - scale) < 0.01 ? 1 : 0;
        }
    }
    PrintToServer("[HOSTCHECK] TANKSIZE map=%s when=%s scale=%.2f long=%.0f wide=%.0f high=%.0f parts=%d/%d nodes=%d through=%d through_full=%d",
        map, when, scale, x > y ? x : y, wide, high, sized, parts, count,
        CountTankWalls(nodes, count, wide, high), CountTankWalls(nodes, count, wide / scale, high / scale));
}
