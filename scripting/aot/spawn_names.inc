// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_SPAWN_NAMES_INCLUDED
    #endinput
#endif
#define _AOT_SPAWN_NAMES_INCLUDED

// AOT: spawn points a mission needs after the map loaded, and keeping them on.
// Included from aot.sp.
//
// Missions written for MvM maps send robots to named spawn points
// (spawnbot_giant, spawnbot_mission_sniper, ...). Most of them come with the
// map (spawns.inc), but a mission loaded later (AOT_LoadMission) can name
// others, and TF2 rejects the whole mission file when one "Where" name is
// unknown ("Invalid Where argument"), so no wave would load. Every missing
// name takes spare points of the map before the mission is loaded
// (spawn_spare.inc); those keep the name over round restarts. Only when no
// spare point is left does the name get a copy of each BLU "spawnbot" point,
// and such a copy lasts until the next round restart.

float g_NextAotSpawnCheckAt;

// A BLU spawn point at source's place, named name. False when it could not
// be made.
bool CreateAotSpawnCopy(int source, const char[] name)
{
    float origin[3];
    float angles[3];
    GetEntPropVector(source, Prop_Data, "m_vecAbsOrigin", origin);
    GetEntPropVector(source, Prop_Data, "m_angAbsRotation", angles);
    int copy = CreateEntityByName("info_player_teamspawn");
    if (copy == -1)
    {
        return false;
    }
    DispatchKeyValue(copy, "targetname", name);
    char team[4];
    IntToString(GetAotRobotTeam(), team, sizeof(team));
    DispatchKeyValue(copy, "TeamNum", team);
    DispatchKeyValueVector(copy, "origin", origin);
    DispatchKeyValueVector(copy, "angles", angles);
    if (!DispatchSpawn(copy))
    {
        AcceptEntityInput(copy, "Kill");
        return false;
    }
    return true;
}

// A spawn point of the robots' team (RED on a reversed map, map_swap.inc).
bool IsAotBlueSpawn(int entity)
{
    return GetEntProp(entity, Prop_Send, "m_iTeamNum") == GetAotRobotTeam();
}

// A map that got no robot spawns at load (no "spawnbot" from AppendAotSpawns)
// gets them where BLU spawns at the start of a round, so any normal map with
// a mission can run as AOT. Spawn rooms BLU only gets later (a forward spawn,
// a Payload checkpoint) are switched off at that moment and are left out.
void EnsureAotDefaultSpawns()
{
    if (CountAotEntitiesNamed("spawnbot", "info_player_teamspawn") > 0)
    {
        return;
    }
    int sources[64];
    int count;
    int source = -1;
    while (count < sizeof(sources) && (source = FindEntityByClassname(source, "info_player_teamspawn")) != -1)
    {
        if (!IsAotBlueSpawn(source) || (HasEntProp(source, Prop_Data, "m_bDisabled") && GetEntProp(source, Prop_Data, "m_bDisabled")))
        {
            continue;
        }
        sources[count++] = source;
    }
    int created;
    for (int index = 0; index < count; index++)
    {
        if (CreateAotSpawnCopy(sources[index], "spawnbot"))
        {
            created++;
        }
    }
    if (created > 0)
    {
        LogMessage("AOT: %s has no robot spawns of its own; the robots come from BLU's %d spawn points", g_AotMap, created);
    }
}

void EnsureAotSpawnNames(const char[] popfile)
{
    EnsureAotDefaultSpawns();
    StringMap names = new StringMap();
    AOT_CollectSpawnNames(popfile, names);
    StringMapSnapshot snapshot = names.Snapshot();
    char name[64];
    for (int i = 0; i < snapshot.Length; i++)
    {
        snapshot.GetKey(i, name, sizeof(name));
        if (CountAotEntitiesNamed(name, "info_player_teamspawn") > 0)
        {
            continue;
        }
        int taken = TakeAotSpareSlot(name, names);
        if (taken > 0)
        {
            LogMessage("AOT: mission %s needs spawn point %s; %d spare spawn points of the map take that name", popfile, name, taken);
            continue;
        }
        int created;
        int source = -1;
        while ((source = FindAotEntityByName("spawnbot", "info_player_teamspawn", source)) != -1)
        {
            if (IsAotBlueSpawn(source) && CreateAotSpawnCopy(source, name))
            {
                created++;
            }
        }
        if (created > 0)
        {
            LogError("AOT: mission %s needs spawn point %s and the map has no spare spawn point left; copied %d BLU spawn points, which last until the next round restart", popfile, name, created);
        }
        else
        {
            LogError("AOT: mission %s needs spawn point %s and the map has no BLU spawnbot to copy", popfile, name);
        }
    }
    delete snapshot;
    delete names;
}

// The spawn point names of the running mission, for TickAotSpawnPoints.
void RememberAotSpawnNames(const char[] loadName)
{
    delete g_AotSpawnNames;
    g_AotSpawnNames = new StringMap();
    AOT_CollectSpawnNames(loadName, g_AotSpawnNames);
    g_NextAotSpawnCheckAt = 0.0;
}

// The server's console loads a mission past AOT (missions.inc): its names
// count as well, or its robots would have no spawn point that is on.
void AddAotSpawnNames(const char[] loadName)
{
    if (g_AotSpawnNames != null)
    {
        AOT_CollectSpawnNames(loadName, g_AotSpawnNames);
        g_NextAotSpawnCheckAt = 0.0;
    }
}

// The mission sends robots to this name.
bool IsAotSpawnNameUsed(const char[] name)
{
    int dummy;
    return StrEqual(name, "spawnbot", false) || (g_AotSpawnNames != null && g_AotSpawnNames.GetValue(name, dummy));
}

// One of AOT's own points under a name the mission does not use: there for a
// mission switched to later (spawns.inc). It is off until then. TF2 lists each
// exit of a spawn room once per spawn point in it that is on
// (CTFNavMesh::DecorateMesh), then reads its list of all areas as far as that
// list is long (CollectSpawnRoomThresholdAreas, when bots of the side that won
// look for the losers). cp_orange_transport_alpha3 has 1212 areas; with 186
// points on in BLU's room the list had 1674 entries, and the server crashed.
bool IsAotSpareSpawnPoint(int entity)
{
    if (GetAotSpawnIdSide(GetEntProp(entity, Prop_Data, "m_iHammerID")) == 0)
    {
        return false;
    }
    char name[64];
    GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
    return !IsAotSpawnNameUsed(name);
}

// A map with stages or checkpoints (Upward, Hoodoo, Thunder Mountain) switches
// every spawn point that is not part of the current stage off when a round
// starts, and the robot spawns are among them: the self-test on Upward found
// "spawnbot: all 16 are disabled" and no robot came. The spawn points the
// mission uses are switched back on, and AOT's own that it does not use off.
void TickAotSpawnPoints()
{
    if (!g_AotRuntime || !AotDue(g_NextAotSpawnCheckAt, 2.0))
    {
        return;
    }
    int enabled;
    int spare;
    char name[64];
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (!HasEntProp(entity, Prop_Data, "m_bDisabled"))
        {
            continue;
        }
        bool off = GetEntProp(entity, Prop_Data, "m_bDisabled") != 0;
        if (IsAotSpareSpawnPoint(entity))
        {
            if (!off)
            {
                AcceptEntityInput(entity, "Disable");
                spare++;
            }
            continue;
        }
        if (!off)
        {
            continue;
        }
        GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
        if (strncmp(name, "spawnbot", 8, false) != 0 && !IsAotSpawnNameUsed(name))
        {
            continue;
        }
        AcceptEntityInput(entity, "Enable");
        enabled++;
    }
    if (enabled > 0)
    {
        LogMessage("AOT: %d robot spawn points the mission uses were off on %s; they are on now", enabled, g_AotMap);
        AotTrace("aot_spawns_on", "count=%d", enabled);
    }
    if (spare > 0)
    {
        LogMessage("AOT: %d robot spawn points the mission does not use are off on %s now", spare, g_AotMap);
    }
}
