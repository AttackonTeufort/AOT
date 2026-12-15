// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// How far the robots of wave 1 got, for aot_host_check.sp's RESULT line.
//
// A robot slot keeps the farthest any of its lives got from where that life
// spawned: robots that take the objective end the round, respawn and wait
// for the next one, and measuring only that last life reported 0 of 23
// robots out on maps where they had just won (cp_daytrip_rc4, cp_grotto).
// A robot objective win in the watch is printed as won=1 too.
//
// After the watch it also prints every flag on the map and where the
// stand-in stands ([HOSTCHECK] FLAG / STANDIN): what the robots could be
// going for when they do not leave their spawn.

#include "norobots.inc"

int g_Spawned;
// Seconds of the wave so far.
int g_RobotTicks;
bool g_RobotsWon;
bool g_Seen[MAXPLAYERS + 1];
float g_Origin[MAXPLAYERS + 1][3];
float g_Far[MAXPLAYERS + 1];

void ResetRobots()
{
    g_Spawned = 0;
    g_RobotTicks = 0;
    g_RobotsWon = false;
    for (int i = 0; i <= MAXPLAYERS; i++)
    {
        g_Seen[i] = false;
        g_Far[i] = 0.0;
    }
}

// A mission robot spawned in the wave: measure this life from where it stands
// one frame later, keeping what its earlier lives got.
void SawRobotSpawn(int client)
{
    g_Spawned++;
    g_Seen[client] = true;
    RequestFrame(Frame_RobotOrigin, GetClientUserId(client));
}

void Frame_RobotOrigin(int userid)
{
    int client = GetClientOfUserId(userid);
    if (client > 0 && IsClientInGame(client))
    {
        GetClientAbsOrigin(client, g_Origin[client]);
    }
}

void MeasureRobots()
{
    WatchNoRobots(g_Spawned, ++g_RobotTicks);
    for (int client = 1; client <= MaxClients; client++)
    {
        if (g_Seen[client] && IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client))
        {
            float now[3];
            GetClientAbsOrigin(client, now);
            float distance = GetVectorDistance(now, g_Origin[client]);
            if (distance > g_Far[client])
            {
                g_Far[client] = distance;
            }
        }
    }
}

// AOT's trace of an objective the robots took (outcome.inc).
void SawObjectiveTrace(const char[] detail)
{
    if (StrContains(detail, "result=red_loses") != -1)
    {
        g_RobotsWon = true;
    }
}

// Robots that got at least far from their spawn, and the farthest one.
int CountMovedRobots(float far, float &farthest)
{
    int moved = 0;
    farthest = 0.0;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!g_Seen[client])
        {
            continue;
        }
        if (g_Far[client] >= far)
        {
            moved++;
        }
        if (g_Far[client] > farthest)
        {
            farthest = g_Far[client];
        }
    }
    return moved;
}

void PrintFlags(int standIn)
{
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        char name[64];
        float at[3];
        GetEntPropString(flag, Prop_Data, "m_iName", name, sizeof(name));
        GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", at);
        PrintToServer("[HOSTCHECK] FLAG index=%d name=%s type=%d team=%d status=%d disabled=%d owner=%d at=%.0f,%.0f,%.0f",
            flag, name[0] != '\0' ? name : "-", GetEntProp(flag, Prop_Send, "m_nType"), GetEntProp(flag, Prop_Send, "m_iTeamNum"),
            GetEntProp(flag, Prop_Send, "m_nFlagStatus"), GetEntProp(flag, Prop_Send, "m_bDisabled"),
            GetEntPropEnt(flag, Prop_Send, "m_hOwnerEntity"), at[0], at[1], at[2]);
    }
    if (standIn > 0 && IsClientInGame(standIn))
    {
        float at[3];
        GetClientAbsOrigin(standIn, at);
        PrintToServer("[HOSTCHECK] STANDIN at=%.0f,%.0f,%.0f round_state=%d", at[0], at[1], at[2], view_as<int>(GameRules_GetRoundState()));
    }
}
