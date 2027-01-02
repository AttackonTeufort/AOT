// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_START_INCLUDED
    #endinput
#endif
#define _AOT_TANK_START_INCLUDED

// AOT Tank: where a Tank starts and its health, by the cart's progress
// (github.com/AttackonTeufort/AOT/issues/14).
// The Tank is the payload while it is out (tank.inc), so it takes over where
// the robots have pushed the cart: it starts at the node of its route nearest
// the cart, not at the start of the track. Its health is scaled by the share
// of the track still ahead, as a Mann vs. Machine Tank's health is made for
// its whole route: a Tank sent when the cart is halfway has half the track to
// go and half its mission health, so the defenders have about as long to
// stop it. It never drops below AOT_TANK_MIN_HEALTH_SHARE of that health.
// A Tank at the start of the track (the cart has not moved, or a wave's
// first Tank) keeps its mission health.
// Included from aot.sp, after tank_live.inc.

#define AOT_TANK_MIN_HEALTH_SHARE 0.25
// The cart counts as on the route when it is this near a node of it.
#define AOT_TANK_CART_NEAR 256.0

// The route node the next Tank starts at: index into g_AotTankRoute.
int g_AotTankStartNode;

// The route node the cart has reached: 0 when it has not moved, is not on
// the route, or the map has no cart. Never the last node: a Tank needs a next.
int FindAotTankCartNode()
{
    int cart = FindAotPayloadCart();
    if (cart == -1 || g_AotTankRoute.Length < 3)
    {
        return 0;
    }
    float origin[3];
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", origin);
    int node = FindAotTankNode(origin, 0);
    float point[3];
    g_AotTankRoute.GetArray(node, point, 3);
    if (GetVectorDistance(point, origin) > AOT_TANK_CART_NEAR)
    {
        return 0;
    }
    return node < g_AotTankRoute.Length - 2 ? node : g_AotTankRoute.Length - 2;
}

// The share of the route's length from node index on, 0.0 to 1.0.
float GetAotTankRouteShareFrom(int node)
{
    float total;
    float ahead;
    float before[3];
    float point[3];
    for (int index = 1; index < g_AotTankRoute.Length; index++)
    {
        g_AotTankRoute.GetArray(index - 1, before, 3);
        g_AotTankRoute.GetArray(index, point, 3);
        float step = GetVectorDistance(before, point);
        total += step;
        if (index > node)
        {
            ahead += step;
        }
    }
    return total > 0.0 ? ahead / total : 1.0;
}

// A Tank of this round still in play.
bool HasAotTanksOut()
{
    for (int row = 0; row < g_AotTanks.Length; row++)
    {
        if (EntRefToEntIndex(g_AotTanks.Get(row, 0)) != INVALID_ENT_REFERENCE)
        {
            return true;
        }
    }
    return false;
}

// Before a Tank spawns: every start node AOT made (BuildAotTankHeads) moves to
// the cart's node and leads on from there. CTFTankBoss::Spawn finds its start
// node by name right after this.
void PlaceAotTankStart()
{
    // Tanks sent while others are out start where the first of them started
    // (tank_cart.inc): the cart rides with the leading one.
    int out = GetAotTankOutNode(HasAotTanksOut());
    g_AotTankStartNode = out >= 0 ? out : GetAotTankLandedStart(FindAotTankCartNode());
    SetAotTankOutNode(g_AotTankStartNode);
    char next[64];
    FormatEx(next, sizeof(next), "%s%d", AOT_TANK_NODE, g_AotTankStartNode + 2);
    float point[3];
    g_AotTankRoute.GetArray(g_AotTankStartNode, point, 3);
    StringMapSnapshot snapshot = g_AotTankStartNames.Snapshot();
    char name[128];
    char target[64];
    for (int index = 0; index < snapshot.Length; index++)
    {
        snapshot.GetKey(index, name, sizeof(name));
        int head = FindAotEntityByName(name, "path_track");
        if (head == -1)
        {
            continue;
        }
        // Only AOT's own heads: they lead into AOT's chain.
        GetEntPropString(head, Prop_Data, "m_target", target, sizeof(target));
        if (strncmp(target, AOT_TANK_NODE, strlen(AOT_TANK_NODE)) != 0 || StrEqual(target, next))
        {
            continue;
        }
        TeleportEntity(head, point, NULL_VECTOR, NULL_VECTOR);
        DispatchKeyValue(head, "target", next);
        // path_track links to its next node by name when it is activated.
        ActivateEntity(head);
    }
    delete snapshot;
}

// aot_blu_tank_health (blu_attack.inc).
ConVar g_CvarAotBluTankHealth;

// After the Tank spawned with its mission health: scaled to the track ahead,
// and for BLU's Tank to the robots, who do far less damage to one than a RED
// team with upgrades: one alone lost 34 to 100% of its health over a whole
// track at mission health 28000.
void ScaleAotTankHealth(int tank, int row)
{
    SetAotTankNode(row, g_AotTankStartNode);
    int health = GetEntProp(tank, Prop_Data, "m_iHealth");
    int max = GetEntProp(tank, Prop_Data, "m_iMaxHealth");
    if (max <= 0)
    {
        max = health;
    }
    float share = GetAotTankRouteShareFrom(g_AotTankStartNode);
    int scaled = max;
    float factor = 1.0;
    if (g_AotTankStartNode > 0)
    {
        factor = share > AOT_TANK_MIN_HEALTH_SHARE ? share : AOT_TANK_MIN_HEALTH_SHARE;
    }
    if (IsAotBluAttack())
    {
        factor *= g_CvarAotBluTankHealth.FloatValue;
    }
    if (factor != 1.0)
    {
        scaled = RoundToCeil(float(max) * factor);
        if (scaled < 1)
        {
            scaled = 1;
        }
        SetEntProp(tank, Prop_Data, "m_iMaxHealth", scaled);
        SetEntProp(tank, Prop_Data, "m_iHealth", scaled);
    }
    LogMessage("AOT: a Tank spawned on %s at node %d of %d of the cart's track (%.0f%% of the track ahead), team %d, health %d of its mission's %d",
        g_AotMap, g_AotTankStartNode + 1, g_AotTankRoute.Length, share * 100.0, GetEntProp(tank, Prop_Send, "m_iTeamNum"), scaled, max);
    AotTrace("aot_tank_health", "node=%d nodes=%d share=%.2f health=%d mission=%d", g_AotTankStartNode + 1, g_AotTankRoute.Length, share, scaled, max);
}

#include "tank_cart.inc"
