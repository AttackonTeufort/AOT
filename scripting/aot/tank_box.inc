// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_BOX_INCLUDED
    #endinput
#endif
#define _AOT_TANK_BOX_INCLUDED

// AOT Tank: what shots and players meet is as big as what they see
// (github.com/AttackonTeufort/AOT/issues/98).
// Each time a Tank turns, TF2 works its box out again from the scaled model and
// then scales the result once more. At 35% of TF2's size the box was 12% of it,
// so rockets went through most of the Tank. TF2 also never turns the box with
// the Tank. Here the box is the full one, scaled once, and it turns with the
// Tank (SOLID_OBB), so it does not fill the track in a bend either.
// Included from tank_size.inc.

#define AOT_SOLID_OBB 3

// TF2's own box of a full size Tank that faces along the x axis.
float g_AotTankFullMins[3];
float g_AotTankFullMaxs[3];

// Before the Tank is scaled.
void KeepAotTankFullBox(int tank)
{
    GetEntPropVector(tank, Prop_Send, "m_vecMins", g_AotTankFullMins);
    GetEntPropVector(tank, Prop_Send, "m_vecMaxs", g_AotTankFullMaxs);
}

// After it is scaled. TF2's own size needs no help.
void StartAotTankBox(int tank)
{
    if (g_AotTankSize >= 0.99 || g_AotTankFullMaxs[0] - g_AotTankFullMins[0] <= 1.0)
    {
        return;
    }
    FitAotTankBox(tank);
    SDKHook(tank, SDKHook_ThinkPost, OnAotTankThought);
}

// TF2 turns the Tank and writes its box in its think.
public void OnAotTankThought(int tank)
{
    float mins[3];
    float maxs[3];
    GetEntPropVector(tank, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(tank, Prop_Send, "m_vecMaxs", maxs);
    float scale = GetEntPropFloat(tank, Prop_Send, "m_flModelScale");
    bool fits = GetEntProp(tank, Prop_Send, "m_nSolidType") == AOT_SOLID_OBB;
    for (int axis = 0; fits && axis < 3; axis++)
    {
        fits = FloatAbs(mins[axis] - g_AotTankFullMins[axis] * scale) < 0.1 && FloatAbs(maxs[axis] - g_AotTankFullMaxs[axis] * scale) < 0.1;
    }
    if (!fits)
    {
        FitAotTankBox(tank);
    }
}

// SetModelScale has TF2 take the box from its unscaled one, scaled once, and
// note where the Tank is solid now.
void FitAotTankBox(int tank)
{
    SetEntProp(tank, Prop_Send, "m_nSolidType", AOT_SOLID_OBB);
    SetEntPropVector(tank, Prop_Send, "m_vecMinsPreScaled", g_AotTankFullMins);
    SetEntPropVector(tank, Prop_Send, "m_vecMaxsPreScaled", g_AotTankFullMaxs);
    SetAotRobotScale(tank, GetEntPropFloat(tank, Prop_Send, "m_flModelScale"));
}
