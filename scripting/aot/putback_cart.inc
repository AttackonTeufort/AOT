// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PUTBACK_CART_INCLUDED
    #endinput
#endif
#define _AOT_PUTBACK_CART_INCLUDED

// AOT: a payload map's cart, and the control points of any map, put back
// (putback.inc). The cart goes to the start node of its watcher's track, or
// to the node it spawned on, or to the node nearest to it, when that is not
// where it stood at the round start; a cart farther than AOT_PUTBACK_CART_RANGE from there is not back.
// Included from aot.sp before putback.inc.

#define AOT_PUTBACK_CART_RANGE 64.0

#include "putback_remake.inc"

// True when the cart and the points are at their start.
bool CheckAotCartsBack(char[] why, int maxlen)
{
    float progress = GetAotCartProgress();
    if (progress > g_AotRecordProgress + 0.01)
    {
        FormatEx(why, maxlen, "the cart is %.0f%% along its track", progress * 100.0);
        return false;
    }
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        int cart = GetAotRecordedState(watcher, AotThingState::disabled) == 1 ? -1 : FindAotWatcherCart(watcher);
        if (cart != -1 && GetAotCartDrift(cart) > AOT_PUTBACK_CART_RANGE)
        {
            FormatEx(why, maxlen, "the cart is %.0f units from its start", GetAotCartDrift(cart));
            return false;
        }
    }
    return CheckAotPointsBack(why, maxlen);
}

// True when every control point has its owner of the round start.
bool CheckAotPointsBack(char[] why, int maxlen)
{
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        int owner = GetEntProp(point, Prop_Send, "m_iTeamNum");
        if (owner != GetAotPointStartOwner(point))
        {
            FormatEx(why, maxlen, "point %d did not go back to its owner (team %d, not %d)", GetEntProp(point, Prop_Data, "m_iPointIndex"), owner, GetAotPointStartOwner(point));
            return false;
        }
    }
    return true;
}

bool PutAotCartsBack(char[] why, int maxlen)
{
    char node[64];
    char spawn[64];
    int moved;
    StopAotPushing();
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        // A map with stages has a watcher for each: the one on at the round
        // start has the cart's first track.
        if (GetAotRecordedState(watcher, AotThingState::disabled) == 1)
        {
            continue;
        }
        int cart = FindAotWatcherCart(watcher);
        if (cart == -1 && !HadAotWatcherCart(watcher))
        {
            continue;
        }
        GetEntPropString(watcher, Prop_Data, "m_iszStartNode", node, sizeof(node));
        if (cart == -1)
        {
            strcopy(why, maxlen, "the map removed the cart");
            return false;
        }
        if (node[0] == '\0' || FindAotEntityByName(node, "path_track") == -1)
        {
            FormatEx(why, maxlen, "the cart has no named start (%s)", node);
            return false;
        }
        float drift = SendAotCartTo(cart, node);
        GetEntPropString(cart, Prop_Data, "m_target", spawn, sizeof(spawn));
        if (drift > AOT_PUTBACK_CART_RANGE && !StrEqual(spawn, node) && FindAotEntityByName(spawn, "path_track") != -1)
        {
            // The node the cart spawned on: a watcher's start can be another.
            drift = SendAotCartTo(cart, spawn);
            strcopy(node, sizeof(node), spawn);
        }
        if (drift > AOT_PUTBACK_CART_RANGE && FindAotCartNode(cart, node, sizeof(node)))
        {
            // The map moved it before the wave (Cactus Canyon's crane).
            drift = SendAotCartTo(cart, node);
        }
        AotTrace("aot_putback_cart", "cart=%d node=%s drift=%.0f", GetEntProp(cart, Prop_Data, "m_iHammerID"), node, drift);
        if (drift > AOT_PUTBACK_CART_RANGE)
        {
            FormatEx(why, maxlen, "the cart is %.0f units from its start", drift);
            return false;
        }
        moved++;
    }
    if (moved == 0)
    {
        strcopy(why, maxlen, "no watcher was on at the round start");
    }
    return moved > 0;
}

// The map can take the push trigger away with robots on it. Its watcher then
// never hears that they left, and pushes the cart on (Cutter: 79 units in
// 1.5 seconds).
void StopAotPushing()
{
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        SetVariantInt(0);
        AcceptEntityInput(watcher, "SetNumTrainCappers");
    }
}

// The named node of the track where the cart stood at the round start.
bool FindAotCartNode(int cart, char[] node, int maxlen)
{
    AotThingState state;
    int index = g_AotThings.FindValue(AotEntRef(cart), AotThingState::ref);
    if (index == -1)
    {
        return false;
    }
    g_AotThings.GetArray(index, state);
    float best = AOT_PUTBACK_CART_RANGE;
    int found = -1;
    int track = -1;
    while ((track = FindEntityByClassname(track, "path_track")) != -1)
    {
        float at[3];
        char name[64];
        GetEntPropVector(track, Prop_Data, "m_vecAbsOrigin", at);
        GetEntPropString(track, Prop_Data, "m_iName", name, sizeof(name));
        if (name[0] != '\0' && GetVectorDistance(at, state.origin) < best)
        {
            best = GetVectorDistance(at, state.origin);
            found = track;
        }
    }
    if (found != -1)
    {
        GetEntPropString(found, Prop_Data, "m_iName", node, maxlen);
    }
    return found != -1;
}

float SendAotCartTo(int cart, const char[] node)
{
    AcceptEntityInput(cart, "Stop");
    SetVariantString(node);
    AcceptEntityInput(cart, "TeleportToPathTrack");
    AcceptEntityInput(cart, "Stop");
    // TF2 puts it on the node itself, but a cart can ride above its track
    // (Vigil: 32 units in the ground, and it did not move).
    AotThingState state;
    int index = g_AotThings.FindValue(AotEntRef(cart), AotThingState::ref);
    float drift = GetAotCartDrift(cart);
    if (index != -1 && drift > 0.1 && drift <= AOT_PUTBACK_CART_RANGE)
    {
        g_AotThings.GetArray(index, state);
        TeleportEntity(cart, state.origin, state.angles, NULL_VECTOR);
    }
    SetAotCartModels(cart);
    return drift;
}

// The cart players see is a physics prop welded to the train. TF2 moves it
// along with the train's first move of a tick only, and turns it around: on
// Vigil it stuck 32 units in the ground, back to front, and the robots stood
// in the train and blocked it. So it goes to its own place and angles.
void SetAotCartModels(int cart)
{
    char name[128];
    char part[128];
    AotThingState state;
    GetEntPropString(cart, Prop_Data, "m_iName", name, sizeof(name));
    int weld = -1;
    while ((weld = FindEntityByClassname(weld, "phys_constraint")) != -1)
    {
        GetEntPropString(weld, Prop_Data, "m_nameAttach1", part, sizeof(part));
        if (name[0] == '\0' || !StrEqual(part, name, false))
        {
            continue;
        }
        GetEntPropString(weld, Prop_Data, "m_nameAttach2", part, sizeof(part));
        int model = part[0] != '\0' ? FindAotEntityByName(part) : -1;
        int index = model != -1 ? g_AotThings.FindValue(AotEntRef(model), AotThingState::ref) : -1;
        if (index != -1)
        {
            g_AotThings.GetArray(index, state);
            TeleportEntity(model, state.origin, state.angles, NULL_VECTOR);
        }
    }
}

// How far a cart is from where it was at the round start.
float GetAotCartDrift(int cart)
{
    AotThingState state;
    int index = g_AotThings.FindValue(AotEntRef(cart), AotThingState::ref);
    if (index == -1)
    {
        return 0.0;
    }
    g_AotThings.GetArray(index, state);
    float at[3];
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", at);
    return GetVectorDistance(at, state.origin);
}

int PutAotPointsBack()
{
    int reset;
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        int owner = GetAotPointStartOwner(point);
        if (GetEntProp(point, Prop_Send, "m_iTeamNum") == owner)
        {
            continue;
        }
        g_AotResettingPoints = true;
        SetVariantInt(owner);
        AcceptEntityInput(point, "SetOwner");
        g_AotResettingPoints = false;
        AotTrace("aot_putback_point", "index=%d owner=%d now=%d", GetEntProp(point, Prop_Data, "m_iPointIndex"), owner, GetEntProp(point, Prop_Send, "m_iTeamNum"));
        reset++;
    }
    return reset;
}

// Its owner at the round start (attackers' on stages before), else the map's.
int GetAotPointStartOwner(int point)
{
    int team = GetAotRecordedState(point, AotThingState::team);
    return team != AOT_NO_STATE ? team : GetEntProp(point, Prop_Data, "m_iDefaultOwner");
}
