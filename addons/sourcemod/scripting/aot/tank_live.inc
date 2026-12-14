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
    if (!StrEqual(classname, "tank_boss") || !IsAotTankWanted())
    {
        return;
    }
    // The populator names the start node and calls Spawn right after this:
    // the chain has to be there now.
    bool route = EnsureAotTankWorld();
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
    int row = g_AotTanks.Push(EntIndexToEntRef(entity));
    g_AotTanks.Set(row, 0, 1);
    g_AotTanks.Set(row, GetGameTime(), 2);
    g_AotTanks.Set(row, 0.0, 3);
    if (g_AotTankRoutePayload)
    {
        HideAotTankCart();
    }
    float origin[3];
    GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
    AotTrace("aot_tank_spawn", "entity=%d kind=%s nodes=%d x=%.0f y=%.0f z=%.0f", entity, g_AotTankRouteKind, g_AotTankRoute.Length, origin[0], origin[1], origin[2]);
}

// A cart that a Tank blocks crushes it at once.
public Action OnAotTankDamage(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    char classname[32];
    if (inflictor > MaxClients && IsValidEntity(inflictor))
    {
        GetEntityClassname(inflictor, classname, sizeof(classname));
        if (StrEqual(classname, "func_tracktrain"))
        {
            damage = 0.0;
            return Plugin_Handled;
        }
    }
    return Plugin_Continue;
}

// The cart, everything riding on it and its push trigger.
void HideAotTankCart()
{
    if (g_AotTankCartParts.Length > 0)
    {
        return;
    }
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "func_tracktrain")) != -1)
    {
        if (!IsAotTankCart(entity))
        {
            continue;
        }
        HideAotTankCartPart(entity);
        int child = MaxClients + 1;
        int total = GetMaxEntities();
        for (child = MaxClients + 1; child < total; child++)
        {
            if (child != entity && IsValidEntity(child) && HasEntProp(child, Prop_Send, "moveparent") && GetEntPropEnt(child, Prop_Send, "moveparent") == entity)
            {
                HideAotTankCartPart(child);
            }
        }
    }
    if (g_AotTankCartParts.Length > 0)
    {
        AotTrace("aot_tank_cart", "hidden=%d", g_AotTankCartParts.Length);
    }
}

// A cart a train watcher watches.
bool IsAotTankCart(int entity)
{
    char name[128];
    char train[128];
    GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        GetEntPropString(watcher, Prop_Data, "m_iszTrain", train, sizeof(train));
        if (name[0] != '\0' && StrEqual(name, train))
        {
            return true;
        }
    }
    return false;
}

void HideAotTankCartPart(int entity)
{
    char classname[64];
    GetEntityClassname(entity, classname, sizeof(classname));
    int row = g_AotTankCartParts.Push(EntIndexToEntRef(entity));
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
    g_AotTankCartParts.Set(row, 0, 3);
    SetEntProp(entity, Prop_Send, "m_nSolidType", 0);
    SetEntityRenderMode(entity, RENDER_NONE);
}

void RestoreAotTankCart()
{
    for (int row = 0; row < g_AotTankCartParts.Length; row++)
    {
        int entity = EntRefToEntIndex(g_AotTankCartParts.Get(row, 0));
        if (entity <= MaxClients || !IsValidEntity(entity))
        {
            continue;
        }
        int solid = g_AotTankCartParts.Get(row, 1);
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
    }
    if (g_AotTankCartParts.Length > 0)
    {
        AotTrace("aot_tank_cart", "restored=%d", g_AotTankCartParts.Length);
    }
    g_AotTankCartParts.Clear();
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

// Every second: a Tank that has not got further for a while is moved on to
// the node it is heading for, and one that sits at the end with no lost
// wave gives BLU the round.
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
            g_AotTanks.Erase(row);
            continue;
        }
        float origin[3];
        GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", origin);
        int best = g_AotTanks.Get(row, 1);
        int nearest = FindAotTankNode(origin, best);
        if (nearest > best)
        {
            g_AotTanks.Set(row, nearest, 1);
            g_AotTanks.Set(row, now, 2);
            best = nearest;
        }
        float end[3];
        g_AotTankRoute.GetArray(g_AotTankRoute.Length - 1, end, 3);
        float flat = SquareRoot((end[0] - origin[0]) * (end[0] - origin[0]) + (end[1] - origin[1]) * (end[1] - origin[1]));
        if (flat < 64.0)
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
        float lastProgress = g_AotTanks.Get(row, 2);
        if (now - lastProgress >= AOT_TANK_STUCK_AFTER && best + 1 < g_AotTankRoute.Length)
        {
            float next[3];
            g_AotTankRoute.GetArray(best + 1, next, 3);
            next[2] += 8.0;
            TeleportEntity(tank, next, NULL_VECTOR, NULL_VECTOR);
            g_AotTanks.Set(row, best + 1, 1);
            g_AotTanks.Set(row, now, 2);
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
