// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PAYLOAD_SPAWNS_INCLUDED
    #endinput
#endif
#define _AOT_PAYLOAD_SPAWNS_INCLUDED

// AOT: on a payload map the robots follow BLU's forward spawn rooms.
// A payload map moves BLU forward as the cart takes its checkpoints: a relay
// switches the next spawn room on (Upward, Badwater, Borneo, Barnblitz) or
// gives a room to BLU (Frontier, Pier). The robot spawn points AOT added
// stand in BLU's first room (spawns.inc), so the robots kept walking the
// whole track after each checkpoint (1.1.1, a tester's report). Now:
//   - a few seconds after each round start, the map's own BLU spawn points
//     that are on are BLU's first room; AOT's robot points standing on them
//     (every name: spawnbot, the mission's names, catalog and spare points)
//     are the ones that move;
//   - once a second: when BLU has spawn points of the map that were not
//     BLU's at the round start, those points are moved there, each first
//     room point to one forward point in turn, so every name gets spread
//     over the new room; when there are none (the cart went back with a
//     round restart, or the map takes the room away), they go back;
//   - hand-placed points (a map file's [spawns], AOT_AddSpawnPoint) stay
//     where they were placed.
// TF2 finds a robot's spawn point by name among the points that are on, at
// the point's current place (CSpawnLocation), so moving the point is enough.
// A round restart makes the map's points again at their places from the map.
// Included from aot.sp.

#define AOT_FORWARD_MAX 64
// The first room is read this long after the round start: the map's round
// start relays switch the rooms of the stage on and off.
#define AOT_FORWARD_SNAPSHOT_DELAY 3.0

// The map's BLU spawn points that were on at the round start.
ArrayList g_AotHomeSpawns;
// AOT's robot points in the first room: entity ref, home slot, x, y, z,
// pitch, yaw, roll.
ArrayList g_AotMovableSpawns;
float g_AotForwardSnapshotAt;
float g_NextAotForwardAt;
// The forward points the robots were last sent to, by entity index.
char g_AotForwardKey[512];

void InitAotPayloadSpawns()
{
    HookEvent("teamplay_round_start", OnAotPayloadRoundStart, EventHookMode_PostNoCopy);
}

void ResetAotPayloadSpawns()
{
    delete g_AotHomeSpawns;
    delete g_AotMovableSpawns;
    g_AotForwardSnapshotAt = 0.0;
    g_AotForwardKey[0] = '\0';
}

public void OnAotPayloadRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    ResetAotPayloadSpawns();
    g_AotForwardSnapshotAt = GetGameTime() + AOT_FORWARD_SNAPSHOT_DELAY;
}

// One of the map's own spawn points: from the map's entity list (a Hammer
// ID), not one AOT or a plugin added, and not a robot point of a map made
// with robot spawns.
bool IsAotMapOwnSpawn(int entity)
{
    int hammer = GetEntProp(entity, Prop_Data, "m_iHammerID");
    if (hammer == 0 || hammer == AOT_PLACED_SPAWN_ID || (hammer >= AOT_SPARE_HAMMER_BASE && hammer < AOT_SPARE_HAMMER_BASE + AOT_SPARE_SLOTS))
    {
        return false;
    }
    char name[64];
    GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
    return strncmp(name, "spawnbot", 8, false) != 0;
}

// A spawn point is a server-only entity: past the networked ones, where
// FindEntityByClassname already returns a reference.
int AotSpawnRef(int entity)
{
    return entity < 0 ? entity : EntIndexToEntRef(entity);
}

bool IsAotSpawnOn(int entity)
{
    return IsAotBlueSpawn(entity) && !GetEntProp(entity, Prop_Data, "m_bDisabled");
}

void TickAotPayloadSpawns()
{
    if (!AotDue(g_NextAotForwardAt, 1.0))
    {
        return;
    }
    if (g_AotForwardSnapshotAt > 0.0 && GetGameTime() >= g_AotForwardSnapshotAt)
    {
        g_AotForwardSnapshotAt = 0.0;
        if (AreAotMapRulesWanted() && FindEntityByClassname(-1, "team_train_watcher") != -1)
        {
            TakeAotHomeSpawns();
        }
    }
    if (g_AotMovableSpawns == null || g_AotMovableSpawns.Length == 0)
    {
        return;
    }
    int targets[AOT_FORWARD_MAX];
    int count;
    char key[512];
    int entity = -1;
    while (count < AOT_FORWARD_MAX && (entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (IsAotSpawnOn(entity) && IsAotMapOwnSpawn(entity) && g_AotHomeSpawns.FindValue(AotSpawnRef(entity)) == -1)
        {
            targets[count++] = entity;
            Format(key, sizeof(key), "%s%d,", key, entity);
        }
    }
    if (StrEqual(key, g_AotForwardKey))
    {
        return;
    }
    strcopy(g_AotForwardKey, sizeof(g_AotForwardKey), key);
    int moved = MoveAotRobotSpawns(targets, count);
    if (count > 0)
    {
        LogMessage("AOT: BLU moved forward on %s; %d robot spawn points moved to BLU's %d new spawn points", g_AotMap, moved, count);
    }
    else
    {
        LogMessage("AOT: BLU is back in its first spawn room on %s; %d robot spawn points moved back", g_AotMap, moved);
    }
    AotTrace("aot_forward_spawns", "forward=%d moved=%d", count, moved);
}

// BLU's first room and AOT's robot points in it.
void TakeAotHomeSpawns()
{
    delete g_AotHomeSpawns;
    delete g_AotMovableSpawns;
    g_AotHomeSpawns = new ArrayList();
    g_AotMovableSpawns = new ArrayList(8);
    ArrayList places = new ArrayList(3);
    float origin[3];
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (IsAotSpawnOn(entity) && IsAotMapOwnSpawn(entity))
        {
            g_AotHomeSpawns.Push(AotSpawnRef(entity));
            GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
            places.PushArray(origin);
        }
    }
    float angles[3];
    float place[3];
    any row[8];
    entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (!IsAotBlueSpawn(entity) || IsAotMapOwnSpawn(entity) || GetEntProp(entity, Prop_Data, "m_iHammerID") == AOT_PLACED_SPAWN_ID)
        {
            continue;
        }
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
        for (int slot = 0; slot < places.Length; slot++)
        {
            places.GetArray(slot, place);
            if (GetVectorDistance(origin, place) > 1.0)
            {
                continue;
            }
            GetEntPropVector(entity, Prop_Data, "m_angAbsRotation", angles);
            row[0] = AotSpawnRef(entity);
            row[1] = slot;
            row[2] = origin[0];
            row[3] = origin[1];
            row[4] = origin[2];
            row[5] = angles[0];
            row[6] = angles[1];
            row[7] = angles[2];
            g_AotMovableSpawns.PushArray(row);
            break;
        }
    }
    delete places;
    AotTrace("aot_forward_home", "home=%d robot_points=%d", g_AotHomeSpawns.Length, g_AotMovableSpawns.Length);
}

// Each robot point to targets[home slot % count], or back home when count
// is 0. Returns how many moved.
int MoveAotRobotSpawns(const int[] targets, int count)
{
    int moved;
    any row[8];
    float origin[3];
    float angles[3];
    for (int index = 0; index < g_AotMovableSpawns.Length; index++)
    {
        g_AotMovableSpawns.GetArray(index, row);
        int entity = EntRefToEntIndex(row[0]);
        if (entity == -1)
        {
            continue;
        }
        if (count > 0)
        {
            int target = targets[view_as<int>(row[1]) % count];
            GetEntPropVector(target, Prop_Data, "m_vecAbsOrigin", origin);
            GetEntPropVector(target, Prop_Data, "m_angAbsRotation", angles);
        }
        else
        {
            for (int axis = 0; axis < 3; axis++)
            {
                origin[axis] = view_as<float>(row[2 + axis]);
                angles[axis] = view_as<float>(row[5 + axis]);
            }
        }
        TeleportEntity(entity, origin, angles, NULL_VECTOR);
        moved++;
    }
    return moved;
}
