// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_CART_LAND_INCLUDED
    #endinput
#endif
#define _AOT_TANK_CART_LAND_INCLUDED

// AOT Tank: how the hidden cart faces on its ride and how it comes back
// (github.com/AttackonTeufort/AOT/issues/99).
// A train turns only while it moves by itself, and TF2 keeps a list of what is
// solid where, which it updates as a thing moves. So a cart that is put
// somewhere and shown again faced any way and let everyone through until
// robots pushed it. Here it gets the facing the train would take at its place,
// TF2 is told that it is solid there, and whoever stands inside it is put
// beside it.
// Included from tank_cart.inc.

// func_tracktrain's spawnflags: it does not tilt on a slope, it never turns.
#define AOT_TRAIN_NO_PITCH 1
#define AOT_TRAIN_NO_TURN 16
// How a train turns (its orientationtype), and a path_track's own angles in
// place of the way to the next one.
#define AOT_TRAIN_FIXED 0
#define AOT_TRAIN_BLEND 2
#define AOT_TRAIN_EASE 3
#define AOT_TRACK_ANGLES 2
// The way ahead a train without wheels looks to turn.
#define AOT_TRAIN_LOOK 100.0
// Where a player inside the cart is put: tried in rings around them.
#define AOT_TANK_CART_RING 12.0
#define AOT_TANK_CART_RINGS 20
#define AOT_TANK_CART_WAYS 16
// Over a step, and down onto the ground beside a raised track.
#define AOT_TANK_CART_STEP 18.0
#define AOT_TANK_CART_DROP 96.0

// The way the train faces at place, share of the way from its track's node
// segment to the next one, as CFuncTrackTrain turns itself.
void GetAotTankCartFacing(int cart, int segment, float share, const float place[3], float facing[3])
{
    facing = g_AotTankCartAngles;
    int flags = GetEntProp(cart, Prop_Data, "m_spawnflags");
    int turning = HasEntProp(cart, Prop_Data, "m_eOrientationType") ? GetEntProp(cart, Prop_Data, "m_eOrientationType") : 1;
    if ((flags & AOT_TRAIN_NO_TURN) || turning == AOT_TRAIN_FIXED)
    {
        return;
    }
    bool turned;
    if (turning == AOT_TRAIN_BLEND || turning == AOT_TRAIN_EASE)
    {
        float next[3];
        turned = GetAotTankNodeFacing(segment, facing) && GetAotTankNodeFacing(segment + 1, next);
        float part = turning == AOT_TRAIN_EASE ? share * share * (3.0 - 2.0 * share) : share;
        for (int axis = 0; turned && axis < 3; axis++)
        {
            float turn = next[axis] - facing[axis];
            turn -= 360.0 * RoundToNearest(turn / 360.0);
            facing[axis] += turn * part;
        }
    }
    else
    {
        turned = GetAotTankWayAhead(cart, segment, place, facing);
    }
    if (!turned)
    {
        facing = g_AotTankCartAngles;
        return;
    }
    if (flags & AOT_TRAIN_NO_PITCH)
    {
        facing[0] = 0.0;
    }
}

// From place to the point the length between the train's wheels further along
// its track. False where the track ends.
bool GetAotTankWayAhead(int cart, int segment, const float place[3], float facing[3])
{
    float left = HasEntProp(cart, Prop_Data, "m_length") ? GetEntPropFloat(cart, Prop_Data, "m_length") : 0.0;
    left = left > 0.0 ? left : AOT_TRAIN_LOOK;
    float from[3];
    from = place;
    if (HasEntProp(cart, Prop_Data, "m_height"))
    {
        from[2] -= GetEntPropFloat(cart, Prop_Data, "m_height");
    }
    float front[3];
    front = from;
    float node[3];
    for (int index = segment + 1; index < g_AotTankCartTrack.Length && left > 0.0; index++)
    {
        int track = EntRefToEntIndex(g_AotTankCartTrack.Get(index, 0));
        if (track == INVALID_ENT_REFERENCE)
        {
            break;
        }
        GetEntPropVector(track, Prop_Data, "m_vecAbsOrigin", node);
        float step = GetVectorDistance(front, node);
        if (step > left)
        {
            for (int axis = 0; axis < 3; axis++)
            {
                front[axis] += (node[axis] - front[axis]) * left / step;
            }
            break;
        }
        front = node;
        left -= step;
    }
    SubtractVectors(front, from, front);
    if (FloatAbs(front[0]) < 0.5 && FloatAbs(front[1]) < 0.5)
    {
        return false;
    }
    GetVectorAngles(front, facing);
    return true;
}

// The way a node of the cart's track points: its own angles, or to the next node.
bool GetAotTankNodeFacing(int index, float facing[3])
{
    int track = EntRefToEntIndex(g_AotTankCartTrack.Get(index, 0));
    if (track == INVALID_ENT_REFERENCE)
    {
        return false;
    }
    if (HasEntProp(track, Prop_Data, "m_eOrientationType") && GetEntProp(track, Prop_Data, "m_eOrientationType") == AOT_TRACK_ANGLES)
    {
        GetEntPropVector(track, Prop_Data, "m_angAbsRotation", facing);
        return true;
    }
    int first = index < g_AotTankCartTrack.Length - 1 ? index : index - 1;
    int from = EntRefToEntIndex(g_AotTankCartTrack.Get(first, 0));
    int to = EntRefToEntIndex(g_AotTankCartTrack.Get(first + 1, 0));
    if (from == INVALID_ENT_REFERENCE || to == INVALID_ENT_REFERENCE)
    {
        return false;
    }
    float a[3];
    float b[3];
    GetEntPropVector(from, Prop_Data, "m_vecAbsOrigin", a);
    GetEntPropVector(to, Prop_Data, "m_vecAbsOrigin", b);
    SubtractVectors(b, a, b);
    GetVectorAngles(b, facing);
    return true;
}

// The cart and all that rides on it, solid again (RestoreAotTankCart): TF2's
// list of what is solid where still has them as not solid. A thing that moves
// is listed again, with everything parented to it, so each is moved up a little
// and back.
void SettleAotTankCart()
{
    float place[3];
    float up[3];
    for (int row = 0; row < g_AotTankCartParts.Length; row++)
    {
        int entity = EntRefToEntIndex(g_AotTankCartParts.Get(row, 0));
        if (!IsAotThing(entity) || view_as<int>(g_AotTankCartParts.Get(row, 1)) < 0)
        {
            continue;
        }
        if (!HasEntProp(entity, Prop_Send, "moveparent") || GetEntPropEnt(entity, Prop_Send, "moveparent") == -1)
        {
            GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", place);
            up = place;
            up[2] += 1.0;
            TeleportEntity(entity, up, NULL_VECTOR, NULL_VECTOR);
            TeleportEntity(entity, place, NULL_VECTOR, NULL_VECTOR);
        }
        EntityCollisionRulesChanged(entity);
    }
}

// ---- Players inside it --------------------------------------------------------------

// Whoever stands where the cart is solid now is put on the nearest ground with
// room that they could have walked to, or on top of the cart.
void FreeAotTankCartPlayers()
{
    float origin[3];
    float mins[3];
    float maxs[3];
    float spot[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        GetEntPropVector(client, Prop_Data, "m_vecAbsOrigin", origin);
        GetEntPropVector(client, Prop_Send, "m_vecMins", mins);
        GetEntPropVector(client, Prop_Send, "m_vecMaxs", maxs);
        // The map itself takes part in every trace: entity 0.
        TR_TraceHullFilter(origin, origin, mins, maxs, MASK_PLAYERSOLID, FilterAotTankCart);
        if (!TR_DidHit() || TR_GetEntityIndex() <= 0)
        {
            continue;
        }
        bool found = FindAotTankCartSide(client, origin, mins, maxs, spot) || FindAotTankCartTop(client, origin, mins, maxs, spot);
        if (found)
        {
            TeleportEntity(client, spot, NULL_VECTOR, NULL_VECTOR);
        }
        else
        {
            LogMessage("AOT: the cart came back on %N at %.0f %.0f %.0f on %s, with no room beside it", client, origin[0], origin[1], origin[2], g_AotMap);
        }
        AotTrace("aot_tank_cart_freed", "client=%d found=%d moved=%.0f", client, found, found ? GetVectorDistance(origin, spot) : 0.0);
    }
}

bool FindAotTankCartSide(int client, const float origin[3], const float mins[3], const float maxs[3], float spot[3])
{
    float over[3];
    float side[3];
    over = origin;
    over[2] += AOT_TANK_CART_STEP;
    TR_TraceHullFilter(origin, over, mins, maxs, MASK_PLAYERSOLID, FilterAotTankCartWorld);
    if (TR_StartSolid())
    {
        return false;
    }
    TR_GetEndPosition(over);
    for (int ring = 1; ring <= AOT_TANK_CART_RINGS; ring++)
    {
        for (int way = 0; way < AOT_TANK_CART_WAYS; way++)
        {
            float turn = FLOAT_PI * 2.0 * way / AOT_TANK_CART_WAYS;
            side = over;
            side[0] += Cosine(turn) * ring * AOT_TANK_CART_RING;
            side[1] += Sine(turn) * ring * AOT_TANK_CART_RING;
            TR_TraceHullFilter(over, side, mins, maxs, MASK_PLAYERSOLID, FilterAotTankCartWorld);
            if (TR_DidHit())
            {
                continue;
            }
            spot = side;
            spot[2] -= AOT_TANK_CART_STEP + AOT_TANK_CART_DROP;
            TR_TraceHullFilter(side, spot, mins, maxs, MASK_PLAYERSOLID, FilterAotTankCartAll, client);
            if (TR_DidHit() && !TR_StartSolid())
            {
                TR_GetEndPosition(spot);
                return true;
            }
        }
    }
    return false;
}

bool FindAotTankCartTop(int client, const float origin[3], const float mins[3], const float maxs[3], float spot[3])
{
    float over[3];
    over = origin;
    for (int step = 1; step <= AOT_TANK_CART_RINGS; step++)
    {
        over[2] = origin[2] + step * AOT_TANK_CART_RING;
        TR_TraceHullFilter(over, over, mins, maxs, MASK_PLAYERSOLID, FilterAotTankCartAll, client);
        if (!TR_DidHit())
        {
            spot = over;
            return true;
        }
    }
    return false;
}

// The cart and what rides on it, nothing else.
public bool FilterAotTankCart(int entity, int contentsMask)
{
    return entity > MaxClients && IsValidEntity(entity) && g_AotTankCartParts.FindValue(AotEntRef(entity)) != -1;
}

// The map and what stands in it, without the cart and the players.
public bool FilterAotTankCartWorld(int entity, int contentsMask)
{
    return entity == 0 || (entity > MaxClients && !FilterAotTankCart(entity, contentsMask));
}

// Everything this player cannot stand in.
public bool FilterAotTankCartAll(int entity, int contentsMask, int client)
{
    if (entity >= 1 && entity <= MaxClients)
    {
        return entity != client && GetClientTeam(entity) != GetClientTeam(client);
    }
    return true;
}
