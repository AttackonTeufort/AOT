// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_SIZE_INCLUDED
    #endinput
#endif
#define _AOT_TANK_SIZE_INCLUDED

// AOT Tank: as big as the map's payload cart
// (github.com/AttackonTeufort/AOT/issues/30).
// TF2's Tank is made for the wide roads of Mann vs. Machine maps. A payload
// track is as wide as its cart, and TF2 drives a Tank from node to node without
// looking at how big it is, so at full size its sides and roof went through
// walls, gates and ceilings. So a Tank gets the footprint of the cart whose
// track it takes, and tank_box.inc keeps its collision box that size. aot_tank_size sets one size for every map instead.
// Included from aot.sp, after tank_live.inc.

// The smallest and largest share of TF2's own size the cart may give a Tank,
// and the share for a cart with no size to measure.
#define AOT_TANK_SIZE_LEAST 0.35
#define AOT_TANK_SIZE_MOST 0.7
#define AOT_TANK_SIZE_PLAIN 0.5

ConVar g_CvarAotTankSize;
// The last Tank's, for its wreck.
float g_AotTankSize = 1.0;

// Reads g_AotTankSize, so it comes after it.
#include "tank_box.inc"

void InitAotTankSize()
{
    g_CvarAotTankSize = CreateConVar("aot_tank_size", "0", "Share of TF2's own size a Tank has on a payload map (0: as big as the map's cart, 1: TF2's size)", _, true, 0.0, true, 1.0);
}

// An entity's own box: its long side, its short side, its height.
void GetAotBoxSize(int entity, float size[3])
{
    float mins[3];
    float maxs[3];
    GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
    float x = maxs[0] - mins[0];
    float y = maxs[1] - mins[1];
    size[0] = x > y ? x : y;
    size[1] = x > y ? y : x;
    size[2] = maxs[2] - mins[2];
}

// The cart as players see it: the largest model riding on the train, or the
// train itself when it carries none (its brushes are the cart then).
bool GetAotCartSize(float size[3])
{
    int cart = FindAotPayloadCart();
    if (cart == -1)
    {
        return false;
    }
    bool found;
    float box[3];
    int child = -1;
    while ((child = FindEntityByClassname(child, "prop_dynamic*")) != -1)
    {
        if (GetEntPropEnt(child, Prop_Send, "moveparent") != cart)
        {
            continue;
        }
        GetAotBoxSize(child, box);
        if (!found || box[0] * box[1] > size[0] * size[1])
        {
            size = box;
            found = true;
        }
    }
    if (!found)
    {
        GetAotBoxSize(cart, size);
    }
    return size[0] > 1.0 && size[1] > 1.0;
}

// After a Tank spawned, before the cart is hidden.
void SizeAotTank(int tank)
{
    float full[3];
    float cart[3];
    GetAotBoxSize(tank, full);
    KeepAotTankFullBox(tank);
    bool measured = GetAotCartSize(cart);
    g_AotTankSize = g_CvarAotTankSize.FloatValue;
    if (g_AotTankSize <= 0.0)
    {
        g_AotTankSize = AOT_TANK_SIZE_PLAIN;
        if (measured && full[0] > 1.0 && full[1] > 1.0)
        {
            g_AotTankSize = SquareRoot((cart[0] * cart[1]) / (full[0] * full[1]));
            g_AotTankSize = g_AotTankSize < AOT_TANK_SIZE_LEAST ? AOT_TANK_SIZE_LEAST : g_AotTankSize;
            g_AotTankSize = g_AotTankSize > AOT_TANK_SIZE_MOST ? AOT_TANK_SIZE_MOST : g_AotTankSize;
        }
    }
    SetAotRobotScale(tank, g_AotTankSize);
    StartAotTankBox(tank);
    // Its treads and its bomb are models of their own that follow it.
    int part = -1;
    while ((part = FindEntityByClassname(part, "prop_dynamic*")) != -1)
    {
        if (GetEntPropEnt(part, Prop_Send, "moveparent") == tank)
        {
            SetAotRobotScale(part, g_AotTankSize);
        }
    }
    float now[3];
    GetAotBoxSize(tank, now);
    LogMessage("AOT: a Tank on %s is %.0f long, %.0f wide and %.0f high, %.0f%% of TF2's size (the cart: %.0f, %.0f, %.0f)",
        g_AotMap, now[0], now[1], now[2], g_AotTankSize * 100.0, cart[0], cart[1], cart[2]);
    AotTrace("aot_tank_size", "size=%.2f long=%.0f wide=%.0f high=%.0f full_long=%.0f full_wide=%.0f full_high=%.0f cart_long=%.0f cart_wide=%.0f cart_high=%.0f",
        g_AotTankSize, now[0], now[1], now[2], full[0], full[1], full[2], cart[0], cart[1], cart[2]);
}

// The wreck TF2 puts in a destroyed Tank's place.
public void OnAotTankWreckSpawned(int entity)
{
    SetAotRobotScale(entity, g_AotTankSize);
}
