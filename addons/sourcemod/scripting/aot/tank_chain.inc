// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_CHAIN_INCLUDED
    #endinput
#endif
#define _AOT_TANK_CHAIN_INCLUDED

// AOT Tank: the path_track chain and relays a Tank needs.
// Included from aot.sp.

// ---- The chain ---------------------------------------------------------------------

// Plans the route once and makes the nodes and relays when they are missing.
// False when the map has no route for a Tank.
bool EnsureAotTankWorld()
{
    if (!IsAotTankWanted())
    {
        return false;
    }
    SyncAotTankMap();
    if (!g_AotTankRoutePlanned)
    {
        g_AotTankRoutePlanned = true;
        PlanAotTankRoute();
    }
    EnsureAotTankRelays();
    int head = EntRefToEntIndex(g_AotTankChainHead);
    if (IsAotThing(head))
    {
        return g_AotTankRoute.Length >= 2;
    }
    if (g_AotTankRoute.Length < 2)
    {
        // No route: the start names still lead somewhere harmless, so a Tank
        // never falls back to the first path_track of the map, which on a
        // map with a looped track keeps CTFTankBoss::Spawn busy forever. The
        // Tank is removed as it spawns.
        BuildAotTankHeads(-1);
        return false;
    }
    char name[64];
    char target[64];
    float point[3];
    int first = -1;
    int count = g_AotTankRoute.Length;
    int nodes[AOT_TANK_MAX_NODES];
    for (int index = 0; index < count && index < AOT_TANK_MAX_NODES; index++)
    {
        g_AotTankRoute.GetArray(index, point, 3);
        FormatEx(name, sizeof(name), "%s%d", AOT_TANK_NODE, index + 1);
        if (index + 1 < count)
        {
            FormatEx(target, sizeof(target), "%s%d", AOT_TANK_NODE, index + 2);
        }
        else
        {
            target[0] = '\0';
        }
        nodes[index] = CreateAotTankNode(name, target, point);
        if (nodes[index] == -1)
        {
            LogError("AOT could not make Tank path node %d of %d on %s", index + 1, count, g_AotMap);
            for (int made = 0; made < index; made++)
            {
                RemoveEntity(nodes[made]);
            }
            return false;
        }
        HookSingleEntityOutput(nodes[index], "OnPass", OnAotTankNodePassed, false);
        if (first == -1)
        {
            first = nodes[index];
        }
    }
    // Linked once every node exists: a node finds its "next" by name.
    for (int index = 0; index < count && index < AOT_TANK_MAX_NODES; index++)
    {
        ActivateEntity(nodes[index]);
    }
    g_AotTankChainHead = AotEntRef(first);
    BuildAotTankHeads(first);
    return true;
}

// The map moved on to another track after the route was planned
// (attack_replay.inc): a new route, on the watcher that is on now. Not with a
// Tank already under way.
void ReplanAotTankRoute()
{
    if (!g_AotTankRoutePlanned || (g_AotTanks != null && g_AotTanks.Length > 0))
    {
        return;
    }
    char name[128];
    int node = -1;
    while ((node = FindEntityByClassname(node, "path_track")) != -1)
    {
        GetEntPropString(node, Prop_Data, "m_iName", name, sizeof(name));
        any unused;
        if (GetEntProp(node, Prop_Data, "m_iHammerID") == 0 && (strncmp(name, AOT_TANK_NODE, strlen(AOT_TANK_NODE)) == 0 || g_AotTankStartNames.GetValue(name, unused)))
        {
            RemoveEntity(node);
        }
    }
    g_AotTankRoutePlanned = false;
    g_AotTankChainHead = INVALID_ENT_REFERENCE;
    // TF2 takes the removed nodes away at the end of the frame, and the new
    // ones need their names.
    RequestFrame(Frame_AotReplanTankRoute);
}

public void Frame_AotReplanTankRoute()
{
    EnsureAotTankWorldAhead();
}

int CreateAotTankNode(const char[] name, const char[] target, const float origin[3])
{
    int node = CreateEntityByName("path_track");
    if (node == -1)
    {
        return -1;
    }
    DispatchKeyValue(node, "targetname", name);
    if (target[0] != '\0')
    {
        DispatchKeyValue(node, "target", target);
    }
    DispatchKeyValueVector(node, "origin", origin);
    if (!DispatchSpawn(node))
    {
        RemoveEntity(node);
        return -1;
    }
    return node;
}

// One node per StartingPathTrackNode name, at the start of the chain and
// leading into it. first is -1 when there is no route.
void BuildAotTankHeads(int first)
{
    StringMapSnapshot snapshot = g_AotTankStartNames.Snapshot();
    char name[128];
    char target[64];
    float point[3];
    if (first != -1)
    {
        GetEntPropVector(first, Prop_Data, "m_vecAbsOrigin", point);
        FormatEx(target, sizeof(target), "%s2", AOT_TANK_NODE);
    }
    else
    {
        // A dead end of two nodes, so the Tank has a start and a next.
        FormatEx(target, sizeof(target), "%sskip", AOT_TANK_NODE);
        if (FindAotEntityByName(target, "path_track") == -1)
        {
            float far[3] = { 0.0, 0.0, -16000.0 };
            int dead = CreateAotTankNode(target, "", far);
            if (dead != -1)
            {
                ActivateEntity(dead);
            }
        }
        point[2] = -15000.0;
    }
    for (int index = 0; index < snapshot.Length; index++)
    {
        snapshot.GetKey(index, name, sizeof(name));
        int existing = FindAotEntityByName(name);
        if (existing != -1)
        {
            char classname[64];
            GetEntityClassname(existing, classname, sizeof(classname));
            if (!StrEqual(classname, "path_track"))
            {
                LogError("AOT: %s has a %s named %s; a Tank that starts there has no track", g_AotMap, classname, name);
            }
            continue;
        }
        int head = CreateAotTankNode(name, target, point);
        if (head != -1)
        {
            ActivateEntity(head);
        }
    }
    delete snapshot;
}

// The relays the mission's Tanks fire. A missing bomb relay is made and
// watched: when it fires, a Tank has deployed its bomb.
void EnsureAotTankRelays()
{
    char name[128];
    StringMapSnapshot snapshot = g_AotTankBombTargets.Snapshot();
    for (int index = 0; index < snapshot.Length; index++)
    {
        snapshot.GetKey(index, name, sizeof(name));
        if (FindAotEntityByName(name) != -1)
        {
            continue;
        }
        int relay = CreateAotTankRelay(name);
        if (relay != -1)
        {
            HookSingleEntityOutput(relay, "OnTrigger", OnAotTankBombRelay, false);
        }
    }
    delete snapshot;
    snapshot = g_AotTankKilledTargets.Snapshot();
    for (int index = 0; index < snapshot.Length; index++)
    {
        snapshot.GetKey(index, name, sizeof(name));
        if (FindAotEntityByName(name) == -1)
        {
            CreateAotTankRelay(name);
        }
    }
    delete snapshot;
}

int CreateAotTankRelay(const char[] name)
{
    int relay = CreateEntityByName("logic_relay");
    if (relay == -1)
    {
        return -1;
    }
    DispatchKeyValue(relay, "targetname", name);
    // Allow it to fire more than once: every Tank of a mission uses it.
    DispatchKeyValue(relay, "spawnflags", "0");
    if (!DispatchSpawn(relay))
    {
        RemoveEntity(relay);
        return -1;
    }
    return relay;
}

public void OnAotTankBombRelay(const char[] output, int caller, int activator, float delay)
{
    AotTankRobotsWin("relay");
}

// The Tank reached the objective: outcome.inc decides, as for a robot
// capturing the intel or the last point on an AOT map.
void AotTankRobotsWin(const char[] how)
{
    if (g_AotTankDeployHandled || !IsAotTankWanted() || GameRules_GetRoundState() != RoundState_RoundRunning)
    {
        return;
    }
    g_AotTankDeployHandled = true;
    LogMessage("AOT: a Tank deployed its bomb on %s (%s); %s", g_AotMap, how, IsAotBluAttack() ? "BLU's humans win the wave" : "RED loses the wave");
    AotTrace("aot_tank_deploy", "how=%s wave=%d", how, GetAotWave());
    AotAttackersReachedObjective(-1, -1, "tank");
}
