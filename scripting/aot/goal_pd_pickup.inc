// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_PD_PICKUP_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_PD_PICKUP_INCLUDED

// Player Destruction (#71), the pickups: which loose pickup the robots go for,
// who carries points, how far the robots are. The goal, the zones and the
// score are goal_pd.inc's, included right after this file.

// TF_FLAGTYPE_PLAYER_DESTRUCTION in the SDK's ETFFlagType.
#define AOT_PD_FLAG_TYPE 6
// item_teamflag m_nFlagStatus: carried.
#define AOT_PD_FLAG_STOLEN 1
// Seconds a pickup stays the robots' goal while no robot gets nearer to it.
#define AOT_PD_GIVE_UP 15.0
// A robot this much nearer to the pickup is getting there.
#define AOT_PD_PROGRESS 64.0
#define AOT_PD_MAX_SKIPPED 16

// The pickup the marker is on, since when no robot got nearer to it, and how
// near the nearest one was then.
int g_AotPdTarget = INVALID_ENT_REFERENCE;
float g_AotPdTargetSince;
float g_AotPdTargetGap;
// Pickups the robots did not reach, as entity references.
int g_AotPdSkipped[AOT_PD_MAX_SKIPPED] = {INVALID_ENT_REFERENCE, ...};
int g_AotPdNextSkip;

// ---- Pickups -----------------------------------------------------------------------

bool IsAotPdPickup(int flag)
{
    return HasEntProp(flag, Prop_Send, "m_nType") && GetEntProp(flag, Prop_Send, "m_nType") == AOT_PD_FLAG_TYPE;
}

// A pickup on the ground, which nobody carries.
bool IsAotPdLoose(int flag)
{
    if (!IsAotPdPickup(flag) || GetEntProp(flag, Prop_Send, "m_bDisabled") || GetEntProp(flag, Prop_Send, "m_nFlagStatus") == AOT_PD_FLAG_STOLEN)
    {
        return false;
    }
    int owner = GetEntPropEnt(flag, Prop_Send, "m_hOwnerEntity");
    return owner < 1 || owner > MaxClients;
}

// The pickup this client carries, or -1.
int GetAotPdCarried(int client)
{
    int flag = GetEntPropEnt(client, Prop_Send, "m_hItem");
    return flag > MaxClients && IsValidEntity(flag) && IsAotPdPickup(flag) ? flag : -1;
}

int GetAotPdPoints(int flag)
{
    return HasEntProp(flag, Prop_Send, "m_nPointValue") ? GetEntProp(flag, Prop_Send, "m_nPointValue") : -1;
}

// The distance from the place to the nearest robot (with carriers or not);
// -1 with none alive.
float GetAotPdRobotGap(const float place[3], bool carriers)
{
    float nearest = -1.0;
    float origin[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotRobot(client) || (!carriers && GetAotPdCarried(client) != -1))
        {
            continue;
        }
        GetClientAbsOrigin(client, origin);
        float gap = GetVectorDistance(origin, place);
        if (nearest < 0.0 || gap < nearest)
        {
            nearest = gap;
        }
    }
    return nearest;
}

// The distance from the place to the nearest carrier of the team; -1 with none.
float GetAotPdCarrierGap(int team, const float place[3])
{
    float nearest = -1.0;
    float origin[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotClient(client) || !IsPlayerAlive(client) || GetClientTeam(client) != team || GetAotPdCarried(client) == -1)
        {
            continue;
        }
        GetClientAbsOrigin(client, origin);
        float gap = GetVectorDistance(origin, place);
        if (nearest < 0.0 || gap < nearest)
        {
            nearest = gap;
        }
    }
    return nearest;
}

int CountAotPdCarriers(int team)
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotClient(client) && IsPlayerAlive(client) && GetClientTeam(client) == team && GetAotPdCarried(client) != -1)
        {
            count++;
        }
    }
    return count;
}

bool IsAotPdSkipped(int flag)
{
    int ref = AotEntRef(flag);
    for (int index = 0; index < AOT_PD_MAX_SKIPPED; index++)
    {
        if (g_AotPdSkipped[index] == ref)
        {
            return true;
        }
    }
    return false;
}

void SkipAotPdPickup(int flag)
{
    g_AotPdSkipped[g_AotPdNextSkip] = AotEntRef(flag);
    g_AotPdNextSkip = (g_AotPdNextSkip + 1) % AOT_PD_MAX_SKIPPED;
    AotTrace("aot_pd_skip", "pickup=%d gap=%.0f", flag, g_AotPdTargetGap);
}

// The pickup the robots go for, with where it lies, or -1. The one they go
// for already stays while a robot gets nearer to it.
int FindAotPdPickup(float origin[3])
{
    float now = GetGameTime();
    int current = EntRefToEntIndex(g_AotPdTarget);
    if (current != INVALID_ENT_REFERENCE && IsAotPdLoose(current) && !IsAotPdSkipped(current))
    {
        GetEntPropVector(current, Prop_Data, "m_vecAbsOrigin", origin);
        float gap = GetAotPdRobotGap(origin, false);
        if (gap >= 0.0 && gap < g_AotPdTargetGap - AOT_PD_PROGRESS)
        {
            g_AotPdTargetGap = gap;
            g_AotPdTargetSince = now;
        }
        if (now - g_AotPdTargetSince < AOT_PD_GIVE_UP)
        {
            return current;
        }
        SkipAotPdPickup(current);
    }
    g_AotPdTarget = INVALID_ENT_REFERENCE;
    int best = -1;
    float bestGap = -1.0;
    float place[3];
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        if (!IsAotPdLoose(flag) || IsAotPdSkipped(flag))
        {
            continue;
        }
        GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", place);
        float gap = GetAotPdRobotGap(place, false);
        if (gap >= 0.0 && (bestGap < 0.0 || gap < bestGap))
        {
            best = flag;
            bestGap = gap;
            origin = place;
        }
    }
    if (best != -1)
    {
        g_AotPdTarget = AotEntRef(best);
        g_AotPdTargetSince = now;
        g_AotPdTargetGap = bestGap;
        AotTrace("aot_pd_pickup", "pickup=%d points=%d gap=%.0f x=%.0f y=%.0f z=%.0f", best, GetAotPdPoints(best), bestGap, origin[0], origin[1], origin[2]);
    }
    return best;
}

