// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_SPAWN_ROOM_INCLUDED
    #endinput
#endif
#define _AOT_SPAWN_ROOM_INCLUDED

#include <navfile>

// AOT: every robot spawn point has room for a robot.
// TF2 does not spawn a robot at its spawn point, but in the middle of the
// navigation area nearest to it (DoTeleporterOverride), and only where a box a
// little larger than a player fits (IsSpaceToSpawnHere). AOT's robot points
// stand on a team's own spawn points, and in the corner of a spawn room the
// middle of that area can be against a wall. TF2 then tries the same place
// again and again and the wave stops there: on Gold Rush one such corner held
// up the robots before the Tank, so the Tank never came. So each of AOT's
// points is tried as TF2 tries it, and one with no room goes to the nearest
// area of the same room that has it, else to another robot point.
// Looked at after each round start, and whenever the points are moved
// (payload_spawns.inc). Included from aot.sp.

// TF2's box: a player's, 5 units wider on each side and higher, and lifted by
// a stair step.
#define AOT_SPAWN_BOX_HALF 29.0
#define AOT_SPAWN_BOX_TALL 87.0
#define AOT_SPAWN_BOX_LIFT 18.0
// How far a point may move inside its room, and how many areas are tried.
#define AOT_SPAWN_ROOM_RADIUS 400.0
#define AOT_SPAWN_ROOM_TRIES 64
// After payload_spawns.inc has read the first room (AOT_FORWARD_SNAPSHOT_DELAY).
#define AOT_SPAWN_ROOM_DELAY 3.5
// With no room anywhere it looks again, this often and so many times: a lift
// can stand in the only place (vsh_skirmish).
#define AOT_SPAWN_ROOM_AGAIN 10.0
#define AOT_SPAWN_ROOM_LOOKS 6

float g_AotSpawnRoomAt;
int g_AotSpawnRoomLooks;

public bool AotSpawnRoomFilter(int entity, int contentsMask)
{
    if (entity < 1)
    {
        return true;
    }
    if (entity <= MaxClients)
    {
        return false;
    }
    // The spawn rooms' no-entry signs stop only the other team.
    char classname[32];
    GetEntityClassname(entity, classname, sizeof(classname));
    return !StrEqual(classname, "func_respawnroomvisualizer");
}

bool HasAotSpawnBoxRoom(const float place[3])
{
    float at[3];
    float mins[3];
    float maxs[3];
    at = place;
    at[2] += AOT_SPAWN_BOX_LIFT;
    mins[0] = mins[1] = -AOT_SPAWN_BOX_HALF;
    maxs[0] = maxs[1] = AOT_SPAWN_BOX_HALF;
    maxs[2] = AOT_SPAWN_BOX_TALL;
    TR_TraceHullFilter(at, at, mins, maxs, MASK_PLAYERSOLID, AotSpawnRoomFilter);
    return !TR_DidHit() && !TR_StartSolid();
}

// The script below hands its answers back in two fields a spawn point has no
// use for.
int TakeAotSpawnAnswer(int entity, float place[3])
{
    int answer = GetEntProp(entity, Prop_Data, "m_iHealth");
    GetEntPropVector(entity, Prop_Data, "m_vecBaseVelocity", place);
    SetEntProp(entity, Prop_Data, "m_iHealth", 0);
    SetEntPropVector(entity, Prop_Data, "m_vecBaseVelocity", view_as<float>({0.0, 0.0, 0.0}));
    return answer;
}

// Where TF2 would put a robot that comes from this point, and whether it has
// room there. 1 yes, 0 no, -1 when it cannot be told.
int TryAotSpawnPoint(int entity)
{
    SetEntProp(entity, Prop_Data, "m_iHealth", -1);
    RunAotScript(entity, "local a=NavMesh.GetNearestNavArea(self.GetOrigin(),10000,false,true);if(a!=null){NetProps.SetPropVector(self,\"m_vecBaseVelocity\",a.GetCenter());NetProps.SetPropInt(self,\"m_iHealth\",a.HasAttributeTF(%d)?0:1)}", NAVFILE_TF_NO_SPAWNING);
    float place[3];
    int answer = TakeAotSpawnAnswer(entity, place);
    return answer == 1 ? view_as<int>(HasAotSpawnBoxRoom(place)) : answer;
}

// The middle of the nearest area in the same room where a robot has room.
bool FindAotSpawnRoomNear(int entity, const float origin[3], float place[3])
{
    SetEntProp(entity, Prop_Data, "m_iHealth", 0);
    RunAotScript(entity, "self.ValidateScriptScope();local t={},l=[],o=self.GetOrigin();NavMesh.GetNavAreasInRadius(o,%.1f,t);foreach(a in t)if(!a.HasAttributeTF(%d))l.append(a.GetCenter());l.sort(@(x,y)(x-o).LengthSqr()<=>(y-o).LengthSqr());self.GetScriptScope().aot_near<-l;NetProps.SetPropInt(self,\"m_iHealth\",l.len())", AOT_SPAWN_ROOM_RADIUS, NAVFILE_TF_NO_SPAWNING);
    int count = TakeAotSpawnAnswer(entity, place);
    float eye[3];
    float reach[3];
    eye = origin;
    eye[2] += 40.0;
    bool found;
    for (int index = 0; index < count && index < AOT_SPAWN_ROOM_TRIES && !found; index++)
    {
        RunAotScript(entity, "NetProps.SetPropVector(self,\"m_vecBaseVelocity\",self.GetScriptScope().aot_near[%d])", index);
        TakeAotSpawnAnswer(entity, place);
        if (!HasAotSpawnBoxRoom(place))
        {
            continue;
        }
        reach = place;
        reach[2] += 40.0;
        TR_TraceRayFilter(eye, reach, MASK_PLAYERSOLID, RayType_EndPoint, AotSpawnRoomFilter);
        found = !TR_DidHit() && !TR_StartSolid();
    }
    if (count > 0)
    {
        RunAotScript(entity, "delete self.GetScriptScope().aot_near");
    }
    return found;
}

// TF2 works a moved entity's m_vecAbsOrigin out only when something asks for
// it: until then the field holds the place it came from, and payload_spawns.inc
// has just moved the points.
void GetAotSpawnOrigin(int entity, float origin[3])
{
    GetEntPropVector(entity, Prop_Data, GetEntPropEnt(entity, Prop_Data, "m_hMoveParent") == -1 ? "m_vecOrigin" : "m_vecAbsOrigin", origin);
}

bool IsAotSpawnPlace(ArrayList places, int place, const float origin[3])
{
    float at[3];
    for (int axis = 0; axis < 3; axis++)
    {
        at[axis] = view_as<float>(places.Get(place, axis));
    }
    return GetVectorDistance(at, origin) < 1.0;
}

// The points stand in groups, one for each spawn name at the same place, so
// each place is tried once: x, y, z, the answer, and the place to go to.
void CheckAotSpawnRoom()
{
    g_AotSpawnRoomAt = 0.0;
    ArrayList places = new ArrayList(7);
    ArrayList points = new ArrayList(2);
    any row[7];
    float origin[3];
    float target[3];
    int good = -1;
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        int hammer = GetEntProp(entity, Prop_Data, "m_iHammerID");
        if (!IsAotBlueSpawn(entity) || (hammer != AOT_PLACED_SPAWN_ID && GetAotSpawnIdSide(hammer) == 0))
        {
            continue;
        }
        GetAotSpawnOrigin(entity, origin);
        int place = 0;
        while (place < places.Length && !IsAotSpawnPlace(places, place, origin))
        {
            place++;
        }
        if (place == places.Length)
        {
            target = origin;
            int answer = TryAotSpawnPoint(entity);
            if (answer == 0 && FindAotSpawnRoomNear(entity, origin, target))
            {
                answer = 2;
            }
            for (int axis = 0; axis < 3; axis++)
            {
                row[axis] = origin[axis];
                row[4 + axis] = target[axis];
            }
            row[3] = answer;
            places.PushArray(row);
            if (answer == 1 && good == -1)
            {
                good = place;
            }
        }
        row[0] = AotEntRef(entity);
        row[1] = place;
        points.PushArray(row, 2);
    }
    int moved;
    for (int index = 0; index < points.Length; index++)
    {
        int place = points.Get(index, 1);
        int answer = places.Get(place, 3);
        if (answer == 1 || answer == -1 || (answer == 0 && good == -1))
        {
            continue;
        }
        for (int axis = 0; axis < 3; axis++)
        {
            target[axis] = view_as<float>(answer == 2 ? places.Get(place, 4 + axis) : places.Get(good, axis));
        }
        TeleportEntity(EntRefToEntIndex(points.Get(index, 0)), target, NULL_VECTOR, NULL_VECTOR);
        moved++;
    }
    int bad;
    for (int place = 0; place < places.Length; place++)
    {
        int answer = places.Get(place, 3);
        bad += answer == 0 || answer == 2 ? 1 : 0;
        AotTrace("aot_spawn_room", "at=%.0f,%.0f,%.0f room=%d to=%.0f,%.0f,%.0f", places.Get(place, 0), places.Get(place, 1), places.Get(place, 2), answer,
            places.Get(place, 4), places.Get(place, 5), places.Get(place, 6));
    }
    if (moved == 0 && bad > 0 && g_AotSpawnRoomLooks < AOT_SPAWN_ROOM_LOOKS)
    {
        g_AotSpawnRoomLooks++;
        g_AotSpawnRoomAt = GetGameTime() + AOT_SPAWN_ROOM_AGAIN;
        delete places;
        delete points;
        return;
    }
    g_AotSpawnRoomLooks = 0;
    if (moved > 0)
    {
        LogMessage("AOT: a robot has no room at %d of the %d places robots spawn at on %s; their %d spawn points moved to where it has", bad, places.Length, g_AotMap, moved);
    }
    else if (bad > 0)
    {
        LogError("AOT: a robot has no room at any of the %d places robots spawn at on %s", places.Length, g_AotMap);
    }
    delete places;
    delete points;
}

void TickAotSpawnRoom()
{
    if (g_AotSpawnRoomAt > 0.0 && GetGameTime() >= g_AotSpawnRoomAt)
    {
        CheckAotSpawnRoom();
    }
}
