// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// The robot Engineers' nests, for aot_host_check.sp. AOT puts nests on a
// normal map (its engineer_nests.inc); after the watch this prints
//   [HOSTCHECK] NESTS map=<map> nests=<bot_hint_engineer_nest> paired=<nests
//               with a sentry and a teleporter hint of their name>
//               in_spawn=<hints in a spawn room> near_red=<closest hint to a
//               RED spawn, units> near_blu=<the same for BLU>
//               engineers=<robot Engineers seen in the watch>
//               sentries=<most robot sentries up at once>
//               teleporters=<most robot teleporters up at once>
//               areas=<areas of the map's navigation mesh, on a map without
//               a nest, else 0>
//               no_room=<nests where a player who arrives there is stuck>

#include <navfile>

// A round restart takes the nests with it and AOT makes them again within a
// second or two: no nest is only believed on a second look this much later.
#define NESTS_AGAIN 3.0
// TF2 puts an Engineer this far above its nest.
#define NEST_ARRIVE 10.0

int g_NestEngineers;
int g_NestSentries;
int g_NestTeleporters;
bool g_NestEngineerSeen[MAXPLAYERS + 1];

void ResetNests()
{
    g_NestEngineers = 0;
    g_NestSentries = 0;
    g_NestTeleporters = 0;
    for (int i = 0; i <= MAXPLAYERS; i++)
    {
        g_NestEngineerSeen[i] = false;
    }
}

// Once a second in the watch: the robot Engineers and what they built.
void WatchNests()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!g_NestEngineerSeen[client] && IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client)
            && TF2_GetPlayerClass(client) == TFClass_Engineer)
        {
            g_NestEngineerSeen[client] = true;
            g_NestEngineers++;
        }
    }
    int sentries = CountRobotBuildings("obj_sentrygun");
    int teleporters = CountRobotBuildings("obj_teleporter");
    g_NestSentries = sentries > g_NestSentries ? sentries : g_NestSentries;
    g_NestTeleporters = teleporters > g_NestTeleporters ? teleporters : g_NestTeleporters;
}

int CountRobotBuildings(const char[] classname)
{
    int count = 0;
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, classname)) != -1)
    {
        // A robot's: built by a mission bot (BLU, or RED when reversed).
        int builder = GetEntPropEnt(entity, Prop_Send, "m_hBuilder");
        if (builder >= 1 && builder <= MaxClients && IsClientInGame(builder) && AOT_IsMissionBot(builder))
        {
            count++;
        }
    }
    return count;
}

public Action Timer_PrintNests(Handle timer)
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintNests(map, true);
    return Plugin_Stop;
}

void PrintNests(const char[] map, bool again = false)
{
    int nests = 0;
    int paired = 0;
    int inSpawn = 0;
    int noRoom = 0;
    float nearRed = 999999.0;
    float nearBlu = 999999.0;
    char name[64];
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "bot_hint_engineer_nest")) != -1)
    {
        nests++;
        GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
        int sentry = FindNestHint("bot_hint_sentrygun", name);
        int teleporter = FindNestHint("bot_hint_teleporter_exit", name);
        if (sentry != -1 && teleporter != -1)
        {
            paired++;
        }
        noRoom += HasNestRoom(entity) ? 0 : 1;
        int hints[3];
        hints[0] = entity;
        hints[1] = sentry;
        hints[2] = teleporter;
        for (int index = 0; index < 3; index++)
        {
            if (hints[index] == -1)
            {
                continue;
            }
            float origin[3];
            GetEntPropVector(hints[index], Prop_Data, "m_vecAbsOrigin", origin);
            inSpawn += IsInSpawnRoom(origin) ? 1 : 0;
            nearRed = NearestSpawn(origin, TFTeam_Red, nearRed);
            nearBlu = NearestSpawn(origin, TFTeam_Blue, nearBlu);
        }
    }
    if (nests == 0 && !again)
    {
        CreateTimer(NESTS_AGAIN, Timer_PrintNests, _, TIMER_FLAG_NO_MAPCHANGE);
        return;
    }
    PrintToServer("[HOSTCHECK] NESTS map=%s nests=%d paired=%d in_spawn=%d near_red=%.0f near_blu=%.0f engineers=%d sentries=%d teleporters=%d areas=%d no_room=%d",
        map, nests, paired, inSpawn, nests > 0 ? nearRed : 0.0, nests > 0 ? nearBlu : 0.0, g_NestEngineers, g_NestSentries, g_NestTeleporters,
        nests > 0 ? 0 : CountNavAreas(map), noRoom);
}

// Whether a player's box (48 wide, 82 tall) is clear of the map there.
bool HasNestRoom(int nest)
{
    float origin[3];
    GetEntPropVector(nest, Prop_Data, "m_vecAbsOrigin", origin);
    origin[2] += NEST_ARRIVE;
    float mins[3] = {-24.0, -24.0, 1.0};
    float maxs[3] = {24.0, 24.0, 82.0};
    TR_TraceHullFilter(origin, origin, mins, maxs, MASK_PLAYERSOLID, NestRoomFilter);
    bool room = !TR_DidHit() && !TR_StartSolid();
    if (!room)
    {
        PrintToServer("[HOSTCHECK] NO ROOM at the nest at %.0f %.0f %.0f", origin[0], origin[1], origin[2]);
    }
    return room;
}

// The map only: players and what they built may stand there.
public bool NestRoomFilter(int entity, int mask)
{
    return entity == 0;
}

int CountNavAreas(const char[] map)
{
    ArrayList areas = null;
    ArrayList links = null;
    char reason[128];
    int count = LoadNavFileAreas(map, areas, links, reason, sizeof(reason)) ? areas.Length : 0;
    delete areas;
    delete links;
    return count;
}

int FindNestHint(const char[] classname, const char[] name)
{
    char other[64];
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, classname)) != -1)
    {
        GetEntPropString(entity, Prop_Data, "m_iName", other, sizeof(other));
        if (StrEqual(other, name))
        {
            return entity;
        }
    }
    return -1;
}

// Inside the box of any team's func_respawnroom.
bool IsInSpawnRoom(const float point[3])
{
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "func_respawnroom")) != -1)
    {
        float origin[3];
        float mins[3];
        float maxs[3];
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
        GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
        GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
        bool inside = true;
        for (int axis = 0; axis < 3 && inside; axis++)
        {
            inside = point[axis] >= origin[axis] + mins[axis] && point[axis] <= origin[axis] + maxs[axis];
        }
        if (inside)
        {
            return true;
        }
    }
    return false;
}

// The smaller of near and the straight distance to this team's nearest spawn.
float NearestSpawn(const float point[3], TFTeam team, float near)
{
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (GetEntProp(entity, Prop_Send, "m_iTeamNum") != view_as<int>(team))
        {
            continue;
        }
        float origin[3];
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
        float distance = GetVectorDistance(point, origin);
        near = distance < near ? distance : near;
    }
    return near;
}
