// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_LIVE_INCLUDED
    #endinput
#endif
#define _AOT_TANK_LIVE_INCLUDED

// AOT Tank: Tanks in play, the hidden cart, and the admin command.
// Included from aot.sp.

// ---- Tanks -------------------------------------------------------------------------

void HandleAotTankEntityCreated(int entity, const char[] classname)
{
    if (StrEqual(classname, "tank_destruction") && IsAotTankWanted())
    {
        SDKHook(entity, SDKHook_SpawnPost, OnAotTankWreckSpawned);
        return;
    }
    if (!StrEqual(classname, "tank_boss") || !IsAotTankWanted())
    {
        return;
    }
    // The populator names the start node and calls Spawn right after this:
    // the chain has to be there now.
    bool route = EnsureAotTankWorld();
    if (route)
    {
        // From where the cart is (tank_start.inc).
        PlaceAotTankStart();
    }
    SDKHook(entity, SDKHook_SpawnPost, route ? OnAotTankSpawned : OnAotTankSkipped);
}

public void OnAotTankSkipped(int entity)
{
    if (!g_AotTankSkipLogged)
    {
        g_AotTankSkipLogged = true;
        LogMessage("AOT: %s has no Tank route; the wave's Tank is left out", g_AotMap);
    }
    AotTrace("aot_tank_skip", "entity=%d wave=%d", entity, GetAotWave());
    RemoveEntity(entity);
}

public void OnAotTankSpawned(int entity)
{
    SDKHook(entity, SDKHook_OnTakeDamage, OnAotTankDamage);
    int row = g_AotTanks.Push(AotEntRef(entity));
    SetAotTankNode(row, 0);
    g_AotTanks.Set(row, 0.0, 3);
    g_AotTanks.Set(row, 0.0, 4);
    // The Tank spawns on BLU (TF_TEAM_PVE_INVADERS); on a reversed map it
    // plays RED with the other robots, so BLU's humans can hurt it.
    if (IsAotReversed())
    {
        SetEntProp(entity, Prop_Send, "m_iTeamNum", GetAotRobotTeam());
    }
    ScaleAotTankHealth(entity, row);
    StartAotTankScale(entity, row);
    SizeAotTank(entity);
    if (g_AotTankRoutePayload)
    {
        HideAotTankCart();
        // The payload bar follows the leading Tank (tank_cart.inc).
        StartAotTankCartRide();
    }
    float origin[3];
    GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
    AotTrace("aot_tank_spawn", "entity=%d kind=%s nodes=%d x=%.0f y=%.0f z=%.0f", entity, g_AotTankRouteKind, g_AotTankRoute.Length, origin[0], origin[1], origin[2]);
}

// Only players bring a Tank down (github.com/AttackonTeufort/AOT/issues/81):
// a cart that a Tank blocks would crush it at once, and a map's own hazards
// (the explosion and trigger_hurt at the end of a payload track, a saw, a
// train) are not the defenders' doing. A player's weapons, sentries and
// stickies name the player. Damage the Tank does to itself (RemoveHealth)
// still counts.
public Action OnAotTankDamage(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    if (attacker == victim || (attacker >= 1 && attacker <= MaxClients))
    {
        return Plugin_Continue;
    }
    damage = 0.0;
    return Plugin_Handled;
}

// The robots' cart, everything riding on it and its push trigger. On a
// payload race the other team's cart is theirs and stays (tank_cart.inc).
void HideAotTankCart()
{
    if (g_AotTankCartParts.Length > 0)
    {
        return;
    }
    int cart = GetAotTankRouteCart();
    if (cart == -1)
    {
        return;
    }
    HideAotTankCartPart(cart);
    int total = GetMaxEntities();
    for (int child = MaxClients + 1; child < total; child++)
    {
        if (child != cart && IsValidEntity(child) && HasEntProp(child, Prop_Send, "moveparent") && GetEntPropEnt(child, Prop_Send, "moveparent") == cart)
        {
            HideAotTankCartPart(child);
        }
    }
    int welded = HideAotTankCartWelds(cart);
    AotTrace("aot_tank_cart", "hidden=%d welded=%d", g_AotTankCartParts.Length, welded);
}

void HideAotTankCartPart(int entity)
{
    char classname[64];
    GetEntityClassname(entity, classname, sizeof(classname));
    // The cart's sparks and lamps have no solid type to keep (pl_badwater): a
    // particle effect stops, the rest of them cannot be seen without the cart.
    bool particles = StrEqual(classname, "info_particle_system");
    if (!particles && (!HasEntProp(entity, Prop_Send, "m_nSolidType") || !HasEntProp(entity, Prop_Send, "m_nRenderMode")))
    {
        return;
    }
    int row = g_AotTankCartParts.Push(AotEntRef(entity));
    if (particles)
    {
        int active = GetEntProp(entity, Prop_Send, "m_bActive");
        g_AotTankCartParts.Set(row, -2, 1);
        g_AotTankCartParts.Set(row, -1, 2);
        g_AotTankCartParts.Set(row, active, 3);
        if (active)
        {
            AcceptEntityInput(entity, "Stop");
        }
        return;
    }
    if (StrEqual(classname, "trigger_capture_area"))
    {
        int disabled = GetEntProp(entity, Prop_Data, "m_bDisabled");
        g_AotTankCartParts.Set(row, -1, 1);
        g_AotTankCartParts.Set(row, -1, 2);
        g_AotTankCartParts.Set(row, disabled, 3);
        if (!disabled)
        {
            AcceptEntityInput(entity, "Disable");
        }
        return;
    }
    g_AotTankCartParts.Set(row, GetEntProp(entity, Prop_Send, "m_nSolidType"), 1);
    g_AotTankCartParts.Set(row, view_as<int>(GetEntityRenderMode(entity)), 2);
    // The cart's dispenser rides along unseen with the Tank: it heals nobody.
    bool dispenser = StrEqual(classname, "mapobj_cart_dispenser") && HasEntProp(entity, Prop_Send, "m_bDisabled") && !GetEntProp(entity, Prop_Send, "m_bDisabled");
    g_AotTankCartParts.Set(row, dispenser, 3);
    if (dispenser)
    {
        AcceptEntityInput(entity, "Disable");
    }
    SetEntProp(entity, Prop_Send, "m_nSolidType", 0);
    SetEntityRenderMode(entity, RENDER_NONE);
}

void RestoreAotTankCart()
{
    for (int row = 0; row < g_AotTankCartParts.Length; row++)
    {
        int entity = EntRefToEntIndex(g_AotTankCartParts.Get(row, 0));
        if (!IsAotThing(entity))
        {
            continue;
        }
        int solid = g_AotTankCartParts.Get(row, 1);
        if (solid == -2)
        {
            if (g_AotTankCartParts.Get(row, 3))
            {
                AcceptEntityInput(entity, "Start");
            }
            continue;
        }
        if (solid == -1)
        {
            if (!g_AotTankCartParts.Get(row, 3))
            {
                AcceptEntityInput(entity, "Enable");
            }
            continue;
        }
        SetEntProp(entity, Prop_Send, "m_nSolidType", solid);
        SetEntityRenderMode(entity, view_as<RenderMode>(g_AotTankCartParts.Get(row, 2)));
        if (g_AotTankCartParts.Get(row, 3))
        {
            AcceptEntityInput(entity, "Enable");
        }
    }
    if (g_AotTankCartParts.Length > 0)
    {
        AotTrace("aot_tank_cart", "restored=%d", g_AotTankCartParts.Length);
        SettleAotTankCart();
        FreeAotTankCartPlayers();
    }
    g_AotTankCartParts.Clear();
    LandAotTankCart();
}

// The route node nearest a point, from index on.
int FindAotTankNode(const float point[3], int from)
{
    int best = from;
    float bestDistance = -1.0;
    float node[3];
    for (int index = from; index < g_AotTankRoute.Length; index++)
    {
        g_AotTankRoute.GetArray(index, node, 3);
        float distance = GetVectorDistance(node, point);
        if (bestDistance < 0.0 || distance < bestDistance)
        {
            best = index;
            bestDistance = distance;
        }
    }
    return best;
}

// How far a point is above (positive) or below (negative) the track around
// node index, 0.0 within the track's own rise and fall there.
float GetAotTankTrackGap(const float point[3], int index)
{
    float node[3];
    float low = 0.0;
    float high = 0.0;
    bool any = false;
    for (int near = index - 1; near <= index + 1; near++)
    {
        if (near < 0 || near >= g_AotTankRoute.Length)
        {
            continue;
        }
        g_AotTankRoute.GetArray(near, node, 3);
        if (!any || node[2] < low)
        {
            low = node[2];
        }
        if (!any || node[2] > high)
        {
            high = node[2];
        }
        any = true;
    }
    if (!any)
    {
        return 0.0;
    }
    if (point[2] > high)
    {
        return point[2] - high;
    }
    if (point[2] < low)
    {
        return point[2] - low;
    }
    return 0.0;
}

// A Tank is past node index now and heads for the one after it.
void SetAotTankNode(int row, int index)
{
    g_AotTanks.Set(row, index, 1);
    g_AotTanks.Set(row, GetGameTime(), 2);
    g_AotTanks.Set(row, -1.0, 5);
}

// TF2's Tank fires OnPass on each node it reaches, and only then turns to the
// next one. Which node is nearest says nothing about that: where a track winds
// back beside itself (pl_thundermountain), a much later node is right next to
// an early stretch.
public void OnAotTankNodePassed(const char[] output, int caller, int activator, float delay)
{
    if (!IsAotThing(activator))
    {
        return;
    }
    int row = g_AotTanks.FindValue(AotEntRef(activator));
    char name[64];
    GetEntPropString(caller, Prop_Data, "m_iName", name, sizeof(name));
    if (row == -1 || strncmp(name, AOT_TANK_NODE, strlen(AOT_TANK_NODE)) != 0)
    {
        return;
    }
    int index = StringToInt(name[strlen(AOT_TANK_NODE)]) - 1;
    if (index > g_AotTanks.Get(row, 1) && index < g_AotTankRoute.Length)
    {
        SetAotTankNode(row, index);
        AotTrace("aot_tank_node", "entity=%d node=%d nodes=%d", activator, index + 1, g_AotTankRoute.Length);
        if (index == g_AotTankRoute.Length - 1)
        {
            // TF2's Tank starts its bomb deploy here; killed before it ends,
            // it wins nothing (tank_chain.inc).
            LogMessage("AOT: a Tank reached the end of the cart's track on %s and deploys its bomb", g_AotMap);
            AotTrace("aot_tank_deploying", "entity=%d health=%d wave=%d", activator, GetEntProp(activator, Prop_Data, "m_iHealth"), GetAotWave());
        }
    }
}

// Puts a Tank on its next node, past whatever held it: TF2 counts that node as
// reached and sends the Tank on to the one after it.
void MoveAotTankOn(int row, int tank, int best, float now)
{
    float next[3];
    g_AotTankRoute.GetArray(best + 1, next, 3);
    next[2] += 8.0;
    TeleportEntity(tank, next, NULL_VECTOR, NULL_VECTOR);
    g_AotTanks.Set(row, now, 2);
    g_AotTanks.Set(row, 0.0, 4);
}

// Every second: a Tank that has left the track, or has not got further for a
// while, is moved on to the node it is heading for, and one that sits at the
// end with no lost wave gives the robots the round.
float g_NextAotTankTickAt;

void TickAotTank()
{
    if (!AotDue(g_NextAotTankTickAt, 1.0))
    {
        return;
    }
    if (g_AotTanks == null || g_AotTanks.Length == 0)
    {
        if (g_AotTankCartParts != null && g_AotTankCartParts.Length > 0)
        {
            RestoreAotTankCart();
        }
        return;
    }
    float now = GetGameTime();
    for (int row = g_AotTanks.Length - 1; row >= 0; row--)
    {
        int tank = EntRefToEntIndex(g_AotTanks.Get(row, 0));
        if (tank <= MaxClients || !IsValidEntity(tank) || g_AotTankRoute.Length < 2)
        {
            AotTrace("aot_tank_gone", "node=%d nodes=%d", view_as<int>(g_AotTanks.Get(row, 1)) + 1, g_AotTankRoute.Length);
            g_AotTanks.Erase(row);
            continue;
        }
        // Humans joined, left or changed team (tank_scale.inc).
        ApplyAotTankScale(tank, row, false);
        float origin[3];
        GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", origin);
        int best = g_AotTanks.Get(row, 1);
        TakeAotTankPoints(tank, best);
        float end[3];
        g_AotTankRoute.GetArray(g_AotTankRoute.Length - 1, end, 3);
        float flat = SquareRoot((end[0] - origin[0]) * (end[0] - origin[0]) + (end[1] - origin[1]) * (end[1] - origin[1]));
        if (flat < 64.0 && best + 2 >= g_AotTankRoute.Length)
        {
            float endAt = g_AotTanks.Get(row, 3);
            if (endAt <= 0.0)
            {
                g_AotTanks.Set(row, now, 3);
            }
            else if (now - endAt >= AOT_TANK_DEPLOY_GRACE && GetEntProp(tank, Prop_Data, "m_iHealth") > 0)
            {
                AotTankRobotsWin("end of the route");
            }
            continue;
        }
        if (best + 1 >= g_AotTankRoute.Length)
        {
            continue;
        }
        float next[3];
        g_AotTankRoute.GetArray(best + 1, next, 3);
        next[2] = origin[2];
        float left = GetVectorDistance(origin, next);
        float least = g_AotTanks.Get(row, 5);
        if (least < 0.0 || left <= least - AOT_TANK_STEP)
        {
            g_AotTanks.Set(row, left, 5);
            g_AotTanks.Set(row, now, 2);
        }
        float gap = GetAotTankTrackGap(origin, best);
        if (FloatAbs(gap) > AOT_TANK_OFF_TRACK)
        {
            float offAt = g_AotTanks.Get(row, 4);
            if (offAt <= 0.0)
            {
                g_AotTanks.Set(row, now, 4);
            }
            else if (now - offAt >= AOT_TANK_OFF_TRACK_AFTER)
            {
                MoveAotTankOn(row, tank, best, now);
                LogMessage("AOT: a Tank on %s left the track (%.0f units %s it) at %.0f %.0f %.0f; put back on node %d of %d", g_AotMap, FloatAbs(gap), gap > 0.0 ? "above" : "below", origin[0], origin[1], origin[2], best + 2, g_AotTankRoute.Length);
                AotTrace("aot_tank_offtrack", "gap=%.0f node=%d nodes=%d", gap, best + 2, g_AotTankRoute.Length);
                continue;
            }
        }
        else
        {
            g_AotTanks.Set(row, 0.0, 4);
        }
        float lastProgress = g_AotTanks.Get(row, 2);
        if (now - lastProgress >= AOT_TANK_STUCK_AFTER)
        {
            MoveAotTankOn(row, tank, best, now);
            LogMessage("AOT: a Tank on %s made no progress for %.0f s at %.0f %.0f %.0f; moved on to node %d of %d", g_AotMap, AOT_TANK_STUCK_AFTER, origin[0], origin[1], origin[2], best + 2, g_AotTankRoute.Length);
            AotTrace("aot_tank_unstick", "node=%d nodes=%d", best + 2, g_AotTankRoute.Length);
        }
    }
    if (g_AotTanks.Length == 0)
    {
        RestoreAotTankCart();
    }
}

public Action CommandAotTankRoute(int client, int args)
{
    if (!IsAotTankWanted())
    {
        ReplyToCommand(client, "[AOT] No AOT runtime on this map.");
        return Plugin_Handled;
    }
    EnsureAotTankWorld();
    ReplyToCommand(client, "[AOT] Tank route on %s: %s, %d nodes, %.0f units; %d Tanks out", g_AotMap, g_AotTankRouteKind, g_AotTankRoute.Length, GetAotTankRouteLength(), g_AotTanks.Length);
    float point[3];
    for (int index = 0; index < g_AotTankRoute.Length; index += (g_AotTankRoute.Length > 20 ? g_AotTankRoute.Length / 10 : 1))
    {
        g_AotTankRoute.GetArray(index, point, 3);
        ReplyToCommand(client, "  node %d: %.0f %.0f %.0f", index + 1, point[0], point[1], point[2]);
    }
    return Plugin_Handled;
}
