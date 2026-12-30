// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_ROBOT_POOL_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_ROBOT_POOL_INCLUDED

// The AOT host check: the robots that wait on spectator. On a real server TF2
// puts 22 of them there when the first human joins, and a wave takes its
// robots from them. The stand-in is a bot, so TF2 never does it in a test. A
// robot that spawns alone is then made on the spot, but a Squad comes only
// when enough robots wait for all of it, so a mission that opens with a Squad
// failed with "0 of 0 robots" while it runs fine for players (#153).
//   [HOSTCHECK] POOL map=<map> added=<robots made> waiting=<on spectator>

// As many as TF2 keeps (its robots' team size).
#define ROBOT_POOL 22

// Called when the stand-in joins, before wave 1. Robots stay over a map
// change, so only the missing ones are added.
void FillRobotPool(int standIn)
{
    int missing = ROBOT_POOL - CountPoolRobots(standIn, false);
    if (missing > 0)
    {
        ServerCommand("tf_bot_add %d blue noquota", missing);
        ServerExecute();
    }
    BenchPoolRobots(standIn);
    CreateTimer(1.0, Timer_PoolRobots, missing, TIMER_FLAG_NO_MAPCHANGE);
}

// A robot TF2 put on its team a moment later goes to spectator too.
public Action Timer_PoolRobots(Handle timer, int added)
{
    int standIn = GetClientOfUserId(g_StandIn);
    if (!g_Wave)
    {
        BenchPoolRobots(standIn);
    }
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[HOSTCHECK] POOL map=%s added=%d waiting=%d", map, added > 0 ? added : 0, CountPoolRobots(standIn, true));
    return Plugin_Stop;
}

bool IsPoolRobot(int client, int standIn)
{
    return client != standIn && IsClientInGame(client) && IsFakeClient(client) && !IsClientSourceTV(client) && !IsClientReplay(client);
}

int CountPoolRobots(int standIn, bool waiting)
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsPoolRobot(client, standIn) && (!waiting || GetClientTeam(client) == view_as<int>(TFTeam_Spectator)))
        {
            count++;
        }
    }
    return count;
}

void BenchPoolRobots(int standIn)
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsPoolRobot(client, standIn) && GetClientTeam(client) != view_as<int>(TFTeam_Spectator))
        {
            ChangeClientTeam(client, view_as<int>(TFTeam_Spectator));
        }
    }
}
