// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The Tank cart test's look at the cart: how it faces, and what hits it.
// Included from tests/aot_tank_cart_test.sp.

#define WAYS 16
#define HEIGHTS 3
#define FROM 120.0

// The cart, what is parented to it and what is welded to it.
bool g_Family[2049];
int g_Welds;
// Share of the shots and of the players' boxes that hit the map's own cart.
float g_StockShots;
float g_StockBoxes;
// The cart as last measured.
float g_ShownAngles[3];
float g_ShownAt[3];

bool MeasureStock()
{
    if (RobotCart() == -1)
    {
        return false;
    }
    return Measure("stock", true);
}

bool Measure(const char[] name, bool mapsOwn)
{
    int cart = RobotCart();
    if (cart == -1)
    {
        Fail("no_cart");
        return false;
    }
    FindFamily(cart);
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", g_ShownAt);
    GetEntPropVector(cart, Prop_Data, "m_angAbsRotation", g_ShownAngles);
    float shots = HitShare(false);
    float boxes = HitShare(true);
    float off = OffTrack();
    PrintToServer("[TANKCART] CART %s at=(%.0f %.0f %.0f) pitch=%.0f yaw=%.0f off_track=%.0f shots=%.2f players=%.2f welded=%d progress=%.3f",
        name, g_ShownAt[0], g_ShownAt[1], g_ShownAt[2], Turn(g_ShownAngles[0]), Turn(g_ShownAngles[1]), off, shots, boxes, g_Welds, Progress());
    if (mapsOwn)
    {
        g_StockShots = shots;
        g_StockBoxes = boxes;
        return true;
    }
    if (shots < g_StockShots * 0.8)
    {
        Fail("shots");
    }
    if (boxes < g_StockBoxes * 0.8)
    {
        Fail("players");
    }
    if (off > 45.0)
    {
        Fail("facing");
    }
    return true;
}

void FindFamily(int cart)
{
    for (int entity = 0; entity < sizeof(g_Family); entity++)
    {
        g_Family[entity] = false;
    }
    g_Welds = 0;
    g_Family[cart] = true;
    char name[128];
    char first[128];
    char second[128];
    GetEntPropString(cart, Prop_Data, "m_iName", name, sizeof(name));
    int weld = -1;
    while (name[0] != '\0' && (weld = FindEntityByClassname(weld, "phys_constraint")) != -1)
    {
        GetEntPropString(weld, Prop_Data, "m_nameAttach1", first, sizeof(first));
        GetEntPropString(weld, Prop_Data, "m_nameAttach2", second, sizeof(second));
        int model = -1;
        if (StrEqual(first, name, false))
        {
            model = FindNamed("prop_physics*", second);
        }
        else if (StrEqual(second, name, false))
        {
            model = FindNamed("prop_physics*", first);
        }
        if (model != -1 && !g_Family[model])
        {
            g_Family[model] = true;
            g_Welds++;
        }
    }
    // A child's child too: as often as something new was found.
    bool more = true;
    while (more)
    {
        more = false;
        for (int entity = MaxClients + 1; entity < sizeof(g_Family); entity++)
        {
            if (g_Family[entity] || !IsValidEntity(entity) || !HasEntProp(entity, Prop_Send, "moveparent"))
            {
                continue;
            }
            int parent = GetEntPropEnt(entity, Prop_Send, "moveparent");
            if (parent > MaxClients && parent < sizeof(g_Family) && g_Family[parent])
            {
                g_Family[entity] = true;
                more = true;
            }
        }
    }
}

public bool FilterFamily(int entity, int contentsMask)
{
    return entity > MaxClients && entity < sizeof(g_Family) && g_Family[entity];
}

// Shots, or a standing player's box, sent at the cart from all around it. The
// ones that the map stops on the way do not count.
float HitShare(bool boxes)
{
    static const float mins[3] = { -24.0, -24.0, 0.0 };
    static const float maxs[3] = { 24.0, 24.0, 82.0 };
    int hits;
    int all;
    float from[3];
    float to[3];
    for (int height = 0; height < (boxes ? 1 : HEIGHTS); height++)
    {
        for (int way = 0; way < WAYS; way++)
        {
            float turn = DegToRad(g_ShownAngles[1] + 360.0 * way / WAYS);
            to = g_ShownAt;
            to[2] += boxes ? 8.0 : 20.0 * (height + 1);
            from = to;
            from[0] += Cosine(turn) * FROM;
            from[1] += Sine(turn) * FROM;
            if (boxes)
            {
                TR_TraceHullFilter(from, to, mins, maxs, MASK_PLAYERSOLID, FilterFamily);
            }
            else
            {
                TR_TraceRayFilter(from, to, MASK_SHOT, RayType_EndPoint, FilterFamily);
            }
            if (TR_DidHit() && TR_GetEntityIndex() <= 0)
            {
                continue;
            }
            all++;
            hits += TR_DidHit() ? 1 : 0;
        }
    }
    return all > 0 ? float(hits) / float(all) : 0.0;
}

// Degrees between the way the cart faces and the stretch of track nearest to it.
float OffTrack()
{
    float best = -1.0;
    float ahead[3];
    float a[3];
    float b[3];
    float along[3];
    int track = -1;
    while ((track = FindEntityByClassname(track, "path_track")) != -1)
    {
        int next = GetEntPropEnt(track, Prop_Data, "m_pnext");
        if (next <= 0)
        {
            continue;
        }
        GetEntPropVector(track, Prop_Data, "m_vecAbsOrigin", a);
        GetEntPropVector(next, Prop_Data, "m_vecAbsOrigin", b);
        SubtractVectors(b, a, along);
        float span = GetVectorDotProduct(along, along);
        if (span <= 1.0)
        {
            continue;
        }
        float offset[3];
        SubtractVectors(g_ShownAt, a, offset);
        float share = GetVectorDotProduct(offset, along) / span;
        share = share < 0.0 ? 0.0 : (share > 1.0 ? 1.0 : share);
        for (int axis = 0; axis < 3; axis++)
        {
            offset[axis] -= along[axis] * share;
        }
        float far = GetVectorLength(offset);
        if (best < 0.0 || far < best)
        {
            best = far;
            ahead = along;
        }
    }
    float facing[3];
    GetAngleVectors(g_ShownAngles, facing, NULL_VECTOR, NULL_VECTOR);
    return best < 0.0 ? 0.0 : Between(facing, ahead);
}

float Between(const float one[3], const float other[3])
{
    float lengths = GetVectorLength(one) * GetVectorLength(other);
    float cosine = lengths > 0.0 ? GetVectorDotProduct(one, other) / lengths : 1.0;
    cosine = cosine > 1.0 ? 1.0 : (cosine < -1.0 ? -1.0 : cosine);
    return RadToDeg(ArcCosine(cosine));
}

float Turn(float angle)
{
    while (angle > 180.0)
    {
        angle -= 360.0;
    }
    while (angle < -180.0)
    {
        angle += 360.0;
    }
    return angle;
}

// Whether this player's box is in the cart.
bool IsInside(int client)
{
    float origin[3];
    float mins[3];
    float maxs[3];
    GetEntPropVector(client, Prop_Data, "m_vecAbsOrigin", origin);
    GetEntPropVector(client, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(client, Prop_Send, "m_vecMaxs", maxs);
    TR_TraceHullFilter(origin, origin, mins, maxs, MASK_PLAYERSOLID, FilterFamily);
    return TR_DidHit() && TR_GetEntityIndex() > 0;
}
