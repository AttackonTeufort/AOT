// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The outside of the Tank's models, as tools/tank-models.ts read it out of
// TF2's files (data/aot_tank_points.txt): the first line is the models' smallest
// and largest x, y and z, each further line "<side> <part> <x> <y> <z> <bare>",
// in the model's own units: x to the front, y to the left, z up. bare is 1 where
// TF2's own hit boxes of the Tank leave the point out.
// Included from tests/aot_tank_hit_test.sp.

enum
{
    SIDE_FRONT,
    SIDE_BACK,
    SIDE_LEFT,
    SIDE_RIGHT,
    SIDE_TOP,
    SIDES
}

#define SLANT_UP 0.0175
#define SLANT_ALONG 0.0105

char g_SideNames[SIDES][] = { "front", "back", "left", "right", "top" };

// [side, part, x, y, z, bare]
ArrayList g_Points;
float g_ModelMins[3];
float g_ModelMaxs[3];

bool ReadPoints()
{
    delete g_Points;
    g_Points = new ArrayList(6);
    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), "data/aot_tank_points.txt");
    File file = OpenFile(path, "r");
    if (file == null)
    {
        return false;
    }
    char line[128];
    char words[6][20];
    bool extents = false;
    while (file.ReadLine(line, sizeof(line)))
    {
        TrimString(line);
        int count = ExplodeString(line, " ", words, sizeof(words), sizeof(words[]));
        if (!extents && count == 6)
        {
            extents = true;
            for (int axis = 0; axis < 3; axis++)
            {
                g_ModelMins[axis] = StringToFloat(words[axis]);
                g_ModelMaxs[axis] = StringToFloat(words[axis + 3]);
            }
        }
        else if (count == 6)
        {
            int row = g_Points.Push(StringToInt(words[0]));
            g_Points.Set(row, StringToInt(words[1]), 1);
            for (int axis = 0; axis < 3; axis++)
            {
                g_Points.Set(row, StringToFloat(words[axis + 2]), axis + 2);
            }
            g_Points.Set(row, StringToInt(words[5]), 5);
        }
    }
    delete file;
    PrintToServer("[TANKHIT] %d points on the Tank's models", g_Points.Length);
    return extents && g_Points.Length > 0;
}

// The Tank's axes in the world: to its front, its left and up.
void TankAxes(int tank, float axes[3][3])
{
    float angles[3];
    GetEntPropVector(tank, Prop_Data, "m_angAbsRotation", angles);
    GetAngleVectors(angles, axes[0], axes[1], axes[2]);
    NegateVector(axes[1]);
}

// A place in the model's units, in the world.
void ToWorld(int tank, const float model[3], float world[3])
{
    float axes[3][3];
    TankAxes(tank, axes);
    float scale = GetEntPropFloat(tank, Prop_Send, "m_flModelScale");
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", world);
    for (int axis = 0; axis < 3; axis++)
    {
        for (int part = 0; part < 3; part++)
        {
            world[part] += axes[axis][part] * model[axis] * scale;
        }
    }
}

// The way out of a side, in the world.
void SideOut(int tank, int side, float away[3])
{
    float axes[3][3];
    TankAxes(tank, axes);
    away = axes[side / 2];
    if (side == SIDE_BACK || side == SIDE_RIGHT)
    {
        NegateVector(away);
    }
}

// The way out along which a shot at a side comes: 1 degree from above and 0.6
// along the side. TF2's trace against a turned box (IntersectRayWithOBB) has no
// tolerance: exactly along the box's own axis both sides of its test are 0 but
// for the rounding, and it passes over some true hits. Nobody aims that exactly.
// tools/tank-models.ts has the same slant.
void AimOut(int tank, int side, float away[3])
{
    float axes[3][3];
    TankAxes(tank, axes);
    SideOut(tank, side, away);
    for (int axis = 0; axis < 3; axis++)
    {
        if (axis == side / 2)
        {
            continue;
        }
        for (int part = 0; part < 3; part++)
        {
            away[part] += axes[axis][part] * (axis == 2 ? SLANT_UP : SLANT_ALONG);
        }
    }
    NormalizeVector(away, away);
}

// The models' extents in the world, around the Tank's origin.
void SeenBox(int tank, float mins[3], float maxs[3])
{
    float origin[3];
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", origin);
    mins = view_as<float>({ 9999.0, 9999.0, 9999.0 });
    maxs = view_as<float>({ -9999.0, -9999.0, -9999.0 });
    for (int index = 0; index < g_Points.Length; index++)
    {
        float world[3];
        PointInWorld(tank, index, world);
        for (int axis = 0; axis < 3; axis++)
        {
            float at = world[axis] - origin[axis];
            mins[axis] = at < mins[axis] ? at : mins[axis];
            maxs[axis] = at > maxs[axis] ? at : maxs[axis];
        }
    }
}

void PointInWorld(int tank, int index, float world[3])
{
    float model[3];
    for (int axis = 0; axis < 3; axis++)
    {
        model[axis] = g_Points.Get(index, axis + 2);
    }
    ToWorld(tank, model, world);
}

// How far a place is from the models' extents: a box turned with the Tank.
float SeenGap(int tank, const float place[3])
{
    float axes[3][3];
    TankAxes(tank, axes);
    float scale = GetEntPropFloat(tank, Prop_Send, "m_flModelScale");
    float offset[3];
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", offset);
    SubtractVectors(place, offset, offset);
    float gap[3];
    for (int axis = 0; axis < 3; axis++)
    {
        float at = GetVectorDotProduct(offset, axes[axis]);
        gap[axis] = Beyond(at, g_ModelMins[axis] * scale, g_ModelMaxs[axis] * scale);
    }
    return GetVectorLength(gap);
}

// How far a place is from the collision box, which turns with the Tank.
float BoxGap(int tank, const float place[3])
{
    float axes[3][3];
    float offset[3];
    float mins[3];
    float maxs[3];
    TankAxes(tank, axes);
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", offset);
    SubtractVectors(place, offset, offset);
    GetEntPropVector(tank, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(tank, Prop_Send, "m_vecMaxs", maxs);
    float gap[3];
    for (int axis = 0; axis < 3; axis++)
    {
        gap[axis] = Beyond(GetVectorDotProduct(offset, axes[axis]), mins[axis], maxs[axis]);
    }
    return GetVectorLength(gap);
}

float Beyond(float at, float least, float most)
{
    return at < least ? least - at : (at > most ? at - most : 0.0);
}

// Whether the Tank's bones are where its models' files put them
// (scripts/vscripts/aot_tank_bones.nut prints it).
void CheckBones(int tank)
{
    SetVariantString("aot_tank_bones");
    AcceptEntityInput(tank, "RunScriptFile");
}
