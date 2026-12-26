// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_FREE_HOLD_INCLUDED
    #endinput
#endif
#define _AOT_BLU_FREE_HOLD_INCLUDED

// AOT: what holds a human in place, and letting it go (blu_free.inc).
// Included from aot.sp, after blu_free.inc.

// ---- What holds it ---------------------------------------------------------------------

bool IsAotHeldOnPurpose(int client)
{
    return GetEntityMoveType(client) == MOVETYPE_NOCLIP || TF2_IsPlayerInCondition(client, TFCond_Taunting) || TF2_IsPlayerInCondition(client, TFCond_Dazed)
        || TF2_IsPlayerInCondition(client, TFCond_HalloweenKart);
}

bool IsAotHeldByGame(int client)
{
    return !IsAotHeldOnPurpose(client) && ((GetEntityFlags(client) & (FL_FROZEN | FL_ATCONTROLS)) != 0 || GetEntityMoveType(client) == MOVETYPE_NONE);
}

// Its box is inside the map, a door or a prop, also when lifted a little.
bool IsAotWedged(int client)
{
    if (GetEntityMoveType(client) == MOVETYPE_NOCLIP)
    {
        return false;
    }
    float at[3];
    GetClientAbsOrigin(client, at);
    if (HasAotHumanRoomAt(client, at))
    {
        return false;
    }
    at[2] += 2.0;
    return !HasAotHumanRoomAt(client, at);
}

bool HasAotHumanRoomAt(int client, const float at[3])
{
    float mins[3];
    float maxs[3];
    GetClientMins(client, mins);
    GetClientMaxs(client, maxs);
    TR_TraceHullFilter(at, at, mins, maxs, MASK_PLAYERSOLID, AotFreeWallFilter, client);
    return !TR_StartSolid() && !TR_DidHit();
}

// The map, and what stands in it as firmly. A building, a dropped weapon or a
// player is not (they have a collision group of their own), and a team's
// barrier holds only the other team.
public bool AotFreeWallFilter(int entity, int contentsMask, any client)
{
    if (entity == 0)
    {
        return true;
    }
    if (entity <= MaxClients || !IsValidEntity(entity) || !HasEntProp(entity, Prop_Data, "m_CollisionGroup") || GetEntProp(entity, Prop_Data, "m_CollisionGroup") != 0)
    {
        return false;
    }
    char classname[64];
    GetEntityClassname(entity, classname, sizeof(classname));
    return !StrEqual(classname, "func_respawnroomvisualizer") && !StrEqual(classname, "func_forcefield") && StrContains(classname, "obj_") != 0;
}

// Everything but the human and its team: a robot in the way is in the way.
public bool AotFreeWayFilter(int entity, int contentsMask, any client)
{
    return entity != client && (entity < 1 || entity > MaxClients || GetClientTeam(entity) != GetClientTeam(client));
}

public bool AotFreeWorldFilter(int entity, int contentsMask)
{
    return entity == 0;
}

// Nothing stands in the way it walks, a step up counted in.
bool IsAotWayFree(int client)
{
    float at[3];
    float ahead[3];
    float mins[3];
    float maxs[3];
    float heading[3];
    GetClientAbsOrigin(client, at);
    GetClientMins(client, mins);
    GetClientMaxs(client, maxs);
    heading = g_AotFree[client].heading;
    at[2] += AOT_FREE_STEP;
    for (int axis = 0; axis < 3; axis++)
    {
        ahead[axis] = at[axis] + heading[axis] * AOT_FREE_MOVED;
    }
    TR_TraceHullFilter(at, ahead, mins, maxs, MASK_PLAYERSOLID, AotFreeWayFilter, client);
    return !TR_StartSolid() && !TR_DidHit();
}

// TF2 counts it at an upgrade station, and it touches none. AOT's own zone
// (blu_upgrades.inc) is the whole spawn room.
bool IsAotZoneStale(int client)
{
    if (!GetEntProp(client, Prop_Send, "m_bInUpgradeZone") || g_AotSpawnUpgradeZone[client])
    {
        return false;
    }
    float at[3];
    float mins[3];
    float maxs[3];
    GetClientAbsOrigin(client, at);
    GetClientMins(client, mins);
    GetClientMaxs(client, maxs);
    for (int axis = 0; axis < 3; axis++)
    {
        mins[axis] -= 32.0;
        maxs[axis] += 32.0;
    }
    int station = -1;
    while ((station = FindEntityByClassname(station, "func_upgradestation")) != -1)
    {
        TR_ClipRayHullToEntity(at, at, mins, maxs, MASK_ALL, station);
        if (TR_StartSolid() || TR_DidHit())
        {
            return false;
        }
    }
    return true;
}

// ---- Free ----------------------------------------------------------------------------------

// Frees a held or wedged human; false when nothing held it.
bool FreeAotHeldHuman(int client, const char[] when)
{
    bool held = IsAotHeldByGame(client);
    bool wedged = IsAotWedged(client);
    if (!held && !wedged)
    {
        return false;
    }
    char what[96];
    FormatEx(what, sizeof(what), "is %s %s; AOT frees it", held ? "held in place" : "wedged in the map", when);
    SayAotHold(client, what);
    LetAotHumanGo(client);
    if (wedged)
    {
        UnwedgeAotHuman(client);
    }
    return true;
}

void LetAotHumanGo(int client)
{
    SetEntityFlags(client, GetEntityFlags(client) & ~(FL_FROZEN | FL_ATCONTROLS));
    if (GetEntityMoveType(client) == MOVETYPE_NONE)
    {
        SetEntityMoveType(client, MOVETYPE_WALK);
    }
}

void UnwedgeAotHuman(int client)
{
    float spot[3];
    float still[3];
    bool found = FindAotFreeSpot(client, spot);
    if (found)
    {
        TeleportEntity(client, spot, NULL_VECTOR, still);
    }
    else
    {
        TF2_RespawnPlayer(client);
    }
    AotTrace("aot_unwedge", "client=%d spot=%d x=%.0f y=%.0f z=%.0f", client, found, spot[0], spot[1], spot[2]);
}

// The nearest place around it with room and a floor, not behind a wall.
bool FindAotFreeSpot(int client, float spot[3])
{
    float at[3];
    float eyes[3];
    float below[3];
    GetClientAbsOrigin(client, at);
    GetClientEyePosition(client, eyes);
    float height = eyes[2] - at[2];
    for (float away = 24.0; away <= 168.0; away += 24.0)
    {
        for (int turn = 0; turn < 16; turn++)
        {
            float angle = DegToRad(45.0 * (turn % 8));
            spot[0] = at[0] + Cosine(angle) * away;
            spot[1] = at[1] + Sine(angle) * away;
            spot[2] = at[2] + (turn < 8 ? 1.0 : AOT_FREE_STEP);
            if (!HasAotHumanRoomAt(client, spot))
            {
                continue;
            }
            below = spot;
            below[2] -= 64.0;
            TR_TraceRayFilter(spot, below, MASK_PLAYERSOLID, RayType_EndPoint, AotFreeWallFilter, client);
            if (!TR_DidHit())
            {
                continue;
            }
            below = spot;
            below[2] += height;
            TR_TraceRayFilter(eyes, below, MASK_PLAYERSOLID, RayType_EndPoint, AotFreeWorldFilter);
            if (!TR_DidHit())
            {
                return true;
            }
        }
    }
    return false;
}

// After the map was put back: a door made again can be where somebody stands.
public Action Timer_AotFreeWedged(Handle timer)
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotHuman(client) && IsPlayerAlive(client) && IsAotWedged(client))
        {
            SayAotHold(client, "stands where the map was put back; AOT moves it");
            UnwedgeAotHuman(client);
        }
    }
    return Plugin_Stop;
}

// The whole state in one line: the next report must not be a guess. No name.
void SayAotHold(int client, const char[] what)
{
    float at[3];
    GetClientAbsOrigin(client, at);
    char state[192];
    FormatEx(state, sizeof(state), "at %.0f %.0f %.0f, flags %x, movetype %d, max speed %.0f, upgrade zone %d, wedged %d, keys %d of %d commands, %.0f s alive", at[0], at[1], at[2],
        GetEntityFlags(client), GetEntityMoveType(client), GetEntPropFloat(client, Prop_Send, "m_flMaxspeed"), GetEntProp(client, Prop_Send, "m_bInUpgradeZone"),
        IsAotWedged(client), g_AotFree[client].lifeWalking, g_AotFree[client].lifeCommands, GetGameTime() - g_AotFree[client].spawnAt);
    LogMessage("AOT: player #%d on %s in wave %d %s (%s)", GetClientUserId(client), g_AotMap, GetAotWave(), what, state);
    AotTrace("aot_hold", "client=%d %s", client, state);
}

// ---- A room out of use --------------------------------------------------------------------

// The human stands in a BLU spawn room TF2 spawns nobody in now, while BLU
// spawns elsewhere. The put back of a won wave shuts such a forward room
// (cp_outpost's, until BLU has point B again), and it opens to nobody in it.
bool IsAotInIdleBluRoom(int client)
{
    if (!AreAotMapRulesWanted() || !IsAotInBluSpawnRoom(client))
    {
        return false;
    }
    float at[3];
    float origin[3];
    GetClientAbsOrigin(client, at);
    bool elsewhere;
    int spawn = -1;
    while ((spawn = FindEntityByClassname(spawn, "info_player_teamspawn")) != -1)
    {
        if (!IsAotTeamSpawnInUse(spawn, TFTeam_Blue))
        {
            continue;
        }
        GetEntPropVector(spawn, Prop_Data, "m_vecAbsOrigin", origin);
        if (GetVectorDistance(at, origin) < AOT_FREE_ROOM)
        {
            return false;
        }
        elsewhere = true;
    }
    return elsewhere;
}
