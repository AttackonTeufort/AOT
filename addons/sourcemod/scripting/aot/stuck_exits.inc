// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_STUCK_EXITS_INCLUDED
    #endinput
#endif
#define _AOT_STUCK_EXITS_INCLUDED

// AOT: where a robot stuck in its spawn room is put (stuck.inc). First a
// place another robot of this map walked to right after leaving a spawn room,
// which is ground the robots can walk on; else the nearest area of the map's
// navigation mesh outside every spawn room. Either way the robot must have
// room to stand there and a way on foot to the robots' goal: under the spawn
// room of cp_priderock_rc1, which robots leave by a jump pad, is a pit.
// Included from aot.sp.

#include <navfile>

// Places robots stood just outside a spawn room, at most this many, and not
// two closer together than AOT_EXIT_SPACING.
#define AOT_EXIT_LIMIT 32
#define AOT_EXIT_SPACING 128.0
// A nav area must be this wide for a robot to be put on it.
#define AOT_EXIT_NAV_WIDTH 40.0
// Nav areas a robot must not be put on: crouch, jump, no-jump and stop areas.
#define AOT_EXIT_NAV_AVOID (NAVFILE_MESH_CROUCH | NAVFILE_MESH_JUMP | NAVFILE_MESH_NO_JUMP | NAVFILE_MESH_STOP)
// Margin around a spawn room's box that still counts as inside it.
#define AOT_EXIT_ROOM_MARGIN 16.0
// The areas with a way to the goal count when they are at least this share of
// the mesh, and are looked up again when the goal is this far from where it was.
#define AOT_EXIT_REACH_SHARE 0.25
#define AOT_EXIT_REACH_MOVED 256.0

ArrayList g_AotExits;
ArrayList g_AotExitNav;
ArrayList g_AotExitNavLinks;
// For each area, whether a robot can walk from it to the goal at g_AotExitReachAt.
ArrayList g_AotExitReach;
float g_AotExitReachAt[3];
// The map the lists above belong to; the nav file is read once per load.
char g_AotExitMap[PLATFORM_MAX_PATH];
bool g_AotExitNavTried;

// The map ends or loads, perhaps the same one again with the other side's
// spawn rooms or a new mesh. The areas of defend_spawn.inc are rows of this mesh.
void ForgetAotExits()
{
    g_AotExitMap[0] = '\0';
    delete g_AotDefendAreas;
}

void PrepareAotExits()
{
    if (g_AotExits != null && StrEqual(g_AotExitMap, g_AotMap))
    {
        return;
    }
    delete g_AotExits;
    delete g_AotExitNav;
    delete g_AotExitNavLinks;
    delete g_AotExitReach;
    g_AotExits = new ArrayList(3);
    g_AotExitNavTried = false;
    strcopy(g_AotExitMap, sizeof(g_AotExitMap), g_AotMap);
}

// Inside a func_respawnroom of any team.
bool IsAotInRespawnRoom(const float point[3])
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
            inside = point[axis] >= origin[axis] + mins[axis] - AOT_EXIT_ROOM_MARGIN && point[axis] <= origin[axis] + maxs[axis] + AOT_EXIT_ROOM_MARGIN;
        }
        if (inside)
        {
            return true;
        }
    }
    return false;
}

// A robot that just left its spawn room on foot: remember where it stands.
void RememberAotSpawnExit(int client)
{
    if (!(GetEntityFlags(client) & FL_ONGROUND))
    {
        return;
    }
    PrepareAotExits();
    float origin[3];
    GetClientAbsOrigin(client, origin);
    if (g_AotExits.Length >= AOT_EXIT_LIMIT || IsAotInRespawnRoom(origin))
    {
        return;
    }
    float known[3];
    for (int index = 0; index < g_AotExits.Length; index++)
    {
        g_AotExits.GetArray(index, known, 3);
        if (GetVectorDistance(known, origin) < AOT_EXIT_SPACING)
        {
            return;
        }
    }
    g_AotExits.PushArray(origin, 3);
}

bool LoadAotExitNav()
{
    if (g_AotExitNavTried)
    {
        return g_AotExitNav != null;
    }
    g_AotExitNavTried = true;
    char reason[128];
    if (!LoadNavFileAreas(g_AotMapFile, g_AotExitNav, g_AotExitNavLinks, reason, sizeof(reason)))
    {
        LogMessage("AOT: robots stuck in a spawn room on %s can only go where other robots walked out (%s)", g_AotMap, reason);
        return false;
    }
    return true;
}

// The areas a robot can walk to its goal from, by the mesh's links. Null when
// there is no goal, or so few areas lead to it that the mesh is in pieces.
ArrayList FindAotExitReach()
{
    int marker = GetAotMarker();
    if (marker == -1 || !LoadAotExitNav() || g_AotExitNav.Length == 0)
    {
        return null;
    }
    float goal[3];
    GetEntPropVector(marker, Prop_Data, "m_vecAbsOrigin", goal);
    if (g_AotExitReach == null || GetVectorDistance(goal, g_AotExitReachAt) > AOT_EXIT_REACH_MOVED)
    {
        g_AotExitReachAt = goal;
        delete g_AotExitReach;
        g_AotExitReach = new ArrayList();
        for (int area = 0; area < g_AotExitNav.Length; area++)
        {
            g_AotExitReach.Push(false);
        }
        ArrayList firsts = null;
        ArrayList sources = ReverseAotNavLinks(g_AotExitNav, g_AotExitNavLinks, firsts);
        ArrayList found = new ArrayList();
        int start = FindAotNavAreaAt(g_AotExitNav, goal);
        if (start != -1)
        {
            g_AotExitReach.Set(start, true);
            found.Push(start);
        }
        for (int next = 0; next < found.Length; next++)
        {
            int area = found.Get(next);
            int last = firsts.Get(area + 1);
            for (int link = firsts.Get(area); link < last; link++)
            {
                int other = sources.Get(link);
                if (!g_AotExitReach.Get(other))
                {
                    g_AotExitReach.Set(other, true);
                    found.Push(other);
                }
            }
        }
        AotTrace("robot_exit_reach", "areas=%d of=%d x=%.0f y=%.0f z=%.0f", found.Length, g_AotExitNav.Length, goal[0], goal[1], goal[2]);
        // The last cell: how many.
        g_AotExitReach.Push(found.Length);
        delete found;
        delete firsts;
        delete sources;
    }
    int count = g_AotExitReach.Get(g_AotExitReach.Length - 1);
    return float(count) >= AOT_EXIT_REACH_SHARE * float(g_AotExitNav.Length) ? g_AotExitReach : null;
}

// A place for this robot with room for it: the skip-th nearest place other
// robots walked out to ("exit"), else the skip-th nearest nav area ("nav").
// Only places with a way to the goal, when the mesh tells. False when there is
// none.
bool FindAotStuckExit(int client, int skip, float destination[3], char[] via, int maxlen)
{
    PrepareAotExits();
    float origin[3];
    GetClientAbsOrigin(client, origin);
    ArrayList places = new ArrayList(4);
    ArrayList reach = FindAotExitReach();
    float point[3];
    for (int index = 0; index < g_AotExits.Length; index++)
    {
        g_AotExits.GetArray(index, point, 3);
        int under = reach != null ? FindAotNavAreaAt(g_AotExitNav, point) : -1;
        if (under == -1 || reach.Get(under))
        {
            PushAotExitPlace(places, origin, point);
        }
    }
    strcopy(via, maxlen, "exit");
    bool found = PickAotExitPlace(client, places, skip, destination);
    if (!found && LoadAotExitNav())
    {
        places.Clear();
        strcopy(via, maxlen, "nav");
        for (int area = 0; area < g_AotExitNav.Length; area++)
        {
            if ((g_AotExitNav.Get(area, NavArea_Flags) & AOT_EXIT_NAV_AVOID) || (g_AotExitNav.Get(area, NavArea_TfFlags) & NAVFILE_TF_NO_SPAWNING)
                || GetNavFileWidth(g_AotExitNav, area) < AOT_EXIT_NAV_WIDTH || (reach != null && !reach.Get(area)))
            {
                continue;
            }
            GetNavFileCenter(g_AotExitNav, area, point);
            PushAotExitPlace(places, origin, point);
        }
        found = PickAotExitPlace(client, places, skip, destination);
    }
    delete places;
    return found;
}

// The nearest place on the mesh outside every spawn room, in place of a point
// inside one. A robot can't walk into the defenders' spawn room, so with the
// marker in there every robot of rd_asteroid stood still.
void MoveAotPointOutOfSpawn(float point[3])
{
    PrepareAotExits();
    if (!IsAotInRespawnRoom(point) || !LoadAotExitNav())
    {
        return;
    }
    float center[3];
    float best[3];
    float nearest = -1.0;
    for (int area = 0; area < g_AotExitNav.Length; area++)
    {
        GetNavFileCenter(g_AotExitNav, area, center);
        float distance = GetVectorDistance(center, point);
        if ((nearest < 0.0 || distance < nearest) && GetNavFileWidth(g_AotExitNav, area) >= AOT_EXIT_NAV_WIDTH && !IsAotInRespawnRoom(center))
        {
            nearest = distance;
            best = center;
        }
    }
    if (nearest >= 0.0)
    {
        point = best;
    }
}

// The middle of a point can be a thing nobody stands on, with no mesh around it.
// TF2's robots then find no way to it, and all of them stood still
// (koth_overcast_final, whose mesh starts 150 units from the middle). Such a
// place moves to the nearest edge of the mesh.
#define AOT_MESH_OFF 72.0

void MoveAotPointOntoMesh(float point[3])
{
    PrepareAotExits();
    if (!LoadAotExitNav())
    {
        return;
    }
    float on[3];
    float best[3];
    float nearest = -1.0;
    for (int area = 0; area < g_AotExitNav.Length; area++)
    {
        on[0] = ClampAotFloat(point[0], GetNavFileFloat(g_AotExitNav, area, NavArea_NwX), GetNavFileFloat(g_AotExitNav, area, NavArea_SeX));
        on[1] = ClampAotFloat(point[1], GetNavFileFloat(g_AotExitNav, area, NavArea_NwY), GetNavFileFloat(g_AotExitNav, area, NavArea_SeY));
        on[2] = GetNavFileZ(g_AotExitNav, area, on[0], on[1]);
        float distance = GetVectorDistance(on, point);
        if (nearest < 0.0 || distance < nearest)
        {
            nearest = distance;
            best = on;
        }
    }
    if (nearest > AOT_MESH_OFF)
    {
        AotTrace("robot_goal_mesh", "off=%.0f x=%.0f y=%.0f z=%.0f", nearest, best[0], best[1], best[2]);
        point = best;
        point[2] += 8.0;
    }
}

float ClampAotFloat(float value, float low, float high)
{
    return value < low ? low : (value > high ? high : value);
}

// A row of the places list: x, y, z and the distance from the robot.
void PushAotExitPlace(ArrayList places, const float origin[3], const float point[3])
{
    float place[4];
    place[0] = point[0];
    place[1] = point[1];
    place[2] = point[2];
    place[3] = GetVectorDistance(origin, point);
    places.PushArray(place, 4);
}

// The skip-th nearest place outside every spawn room where the robot fits.
bool PickAotExitPlace(int client, ArrayList places, int skip, float destination[3])
{
    places.SortCustom(SortAotExitsByDistance);
    float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    float place[4];
    int usable;
    for (int index = 0; index < places.Length; index++)
    {
        places.GetArray(index, place, 4);
        float point[3];
        point[0] = place[0];
        point[1] = place[1];
        point[2] = place[2] + 4.0;
        // On a slope the robot stands a little higher than the ground under
        // its middle (fit.inc).
        if (IsAotInRespawnRoom(point) || !FindAotRobotStandAt(client, point, scale, 0.0, destination)
            || IsAotPlaceTaken(client, destination, scale))
        {
            continue;
        }
        if (usable++ == skip)
        {
            return true;
        }
    }
    return false;
}

// Whether another living player stands where this robot would be put. The
// room checks leave players out, so without this every robot freed in one
// second was put on the same spot, inside each other (pl_upward: ten scouts
// on one exit, none of them moving for two minutes).
bool IsAotPlaceTaken(int client, const float point[3], float scale)
{
    for (int other = 1; other <= MaxClients; other++)
    {
        if (other == client || !IsClientInGame(other) || !IsPlayerAlive(other))
        {
            continue;
        }
        float there[3];
        GetClientAbsOrigin(other, there);
        float reach = 24.0 * (scale + GetEntPropFloat(other, Prop_Send, "m_flModelScale")) + 8.0;
        if (FloatAbs(there[0] - point[0]) < reach && FloatAbs(there[1] - point[1]) < reach && FloatAbs(there[2] - point[2]) < 82.0 * scale + 8.0)
        {
            return true;
        }
    }
    return false;
}

public int SortAotExitsByDistance(int index1, int index2, Handle array, Handle hndl)
{
    ArrayList list = view_as<ArrayList>(array);
    float first = list.Get(index1, 3);
    float second = list.Get(index2, 3);
    return first < second ? -1 : (first > second ? 1 : 0);
}
