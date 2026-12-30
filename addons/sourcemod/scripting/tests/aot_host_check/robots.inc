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
#include "robot_pool.inc"
#include "goal_way.inc"

// Robots no farther than this are watched CLOSE_EXTRA_SECONDS longer, and the
// report says where they stand: 500 units is out of most spawn rooms, but a
// closed gate just behind one also stops them there.
#define CLOSE_UNITS 1200.0
#define CLOSE_EXTRA_SECONDS 45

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

// True while robots that all stayed near their spawn are to be watched on.
bool RobotsStayClose(int extra)
{
    if (extra >= CLOSE_EXTRA_SECONDS || g_RobotsWon || g_Spawned == 0)
    {
        return false;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (g_Seen[client] && g_Far[client] >= CLOSE_UNITS)
        {
            return false;
        }
    }
    return true;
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
    if (moved == 0 || (farthest < CLOSE_UNITS && !g_RobotsWon))
    {
        PrintStillRobots();
    }
    return moved;
}

// No robot got out, or none got far: where each one is, where it came in and how far it can
// walk on from there.
//   [HOSTCHECK] STILL class=<n> from=<x>,<y>,<z> at=<x>,<y>,<z> far=<units>
//   [HOSTCHECK] STILL-WAY from=<x>,<y>,<z> area=<nav area or none> reach=<areas
//               in walking reach> of=<areas on the mesh>
void PrintStillRobots()
{
    int printed;
    for (int client = 1; client <= MaxClients && printed < 12; client++)
    {
        if (!g_Seen[client] || !IsClientInGame(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        float at[3];
        GetClientAbsOrigin(client, at);
        PrintToServer("[HOSTCHECK] STILL class=%d from=%.0f,%.0f,%.0f at=%.0f,%.0f,%.0f far=%.0f", view_as<int>(TF2_GetPlayerClass(client)),
            g_Origin[client][0], g_Origin[client][1], g_Origin[client][2], at[0], at[1], at[2], g_Far[client]);
        if (printed == 0)
        {
            PrintGoalWays(at);
        }
        if (printed++ < 2)
        {
            PrintRobotReach(at);
        }
    }
}

// The mesh as the server has it, which only a script can walk.
void PrintRobotReach(const float at[3])
{
    int script = CreateEntityByName("logic_script");
    if (script == -1)
    {
        return;
    }
    DispatchSpawn(script);
    char code[900];
    FormatEx(code, sizeof(code), "local p=Vector(%.0f,%.0f,%.0f),a=NavMesh.GetNearestNavArea(p,300,false,false),t={};NavMesh.GetAllAreas(t);local seen={},q=[],i=0;if(a){q.append(a);seen[a.GetID()]<-1;while(i<q.len()&&i<4000){local c=q[i++];for(local d=0;d<4;d++){local n={};c.GetAdjacentAreas(d,n);foreach(k,b in n)if(!(b.GetID() in seen)){seen[b.GetID()]<-1;q.append(b)}}}}printl(\"[HOSTCHECK] STILL-WAY from=\"+p.x+\",\"+p.y+\",\"+p.z+\" area=\"+(a?a.GetID():\"none\")+\" reach=\"+q.len()+\" of=\"+t.len())", at[0], at[1], at[2]);
    SetVariantString(code);
    AcceptEntityInput(script, "RunScriptCode");
    RemoveEntity(script);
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
