// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_NAV_CLIMB_CUT_INCLUDED
    #endinput
#endif
#define _AOT_NAV_CLIMB_CUT_INCLUDED

// AOT: robots do not walk to a wall they cannot get up (#141).
// Once on every map AOT runs, the links of the mesh that are too high for a
// robot's jump, and that TF2 plans ways over all the same (nav_climb.inc), are
// taken out of the mesh in the game, so the robots walk around. Only where
// there is another way near: else the link stays, as a robot with no way at
// all stands still in its spawn room, and one at a wall is put past it
// (stuck_field.inc). The map's files stay as they are.
// The work is spread over frames. Included from aot.sp, after stuck_exits.inc.

#include "nav_climb.inc"

// Areas looked at in one frame, and seconds between looks for a mesh.
#define AOT_CLIMB_AREAS 100
#define AOT_CLIMB_WAIT 1.0
#define AOT_CLIMB_ROOMS 32

// The next area to look at; -1 before the mesh is there.
int g_AotClimbNext = -1;
bool g_AotClimbDone;
float g_NextAotClimbAt;
// The links that are too high: [area row, area row, direction]. Null while the
// areas are looked at for the first time.
ArrayList g_AotClimbs;
int g_AotClimbsFound;
int g_AotClimbsCut;

// On every map start and end: the game reads the mesh again with the map.
void ResetAotNavClimb()
{
    delete g_AotClimbs;
    g_AotClimbNext = -1;
    g_AotClimbDone = false;
    g_AotClimbsFound = 0;
    g_AotClimbsCut = 0;
}

// Runs a script that leaves a number on an entity made for it, and returns
// that number; 0 when it left none.
int AskAotNavMesh(const char[] code)
{
    int entity = CreateEntityByName("info_target");
    if (entity == -1)
    {
        return 0;
    }
    SetEntProp(entity, Prop_Data, "m_iHealth", 0);
    RunAotScript(entity, "%s", code);
    int answer = GetEntProp(entity, Prop_Data, "m_iHealth");
    RemoveEntity(entity);
    return answer;
}

// Every frame while AOT runs the map, from OnGameFrame: the next bit of work.
void StepAotNavClimb()
{
    if (g_AotClimbDone)
    {
        return;
    }
    if (g_AotClimbNext == -1)
    {
        // With no mesh in the game yet (AOT may be making one) it waits.
        if (!AotDue(g_NextAotClimbAt, AOT_CLIMB_WAIT) || AskAotNavMesh("NetProps.SetPropInt(self,\"m_iHealth\",NavMesh.GetNavAreaCount())") <= 0)
        {
            return;
        }
        PrepareAotExits();
        if (!LoadAotExitNav())
        {
            g_AotClimbDone = true;
            return;
        }
        delete g_AotClimbs;
        g_AotClimbs = new ArrayList(3);
        g_AotClimbNext = 0;
        return;
    }
    if (g_AotClimbNext < g_AotExitNav.Length)
    {
        FindAotClimbs();
        return;
    }
    if (g_AotClimbs.Length > 0)
    {
        CutAotClimb();
        return;
    }
    delete g_AotClimbs;
    g_AotClimbDone = true;
    AotTrace("aot_nav_climb", "areas=%d found=%d cut=%d", g_AotExitNav.Length, g_AotClimbsFound, g_AotClimbsCut);
    if (g_AotClimbsFound > 0)
    {
        LogMessage("AOT: %d of the ways up on %s are a little too high for a robot's jump; %d of them have another way near and are closed to robots", g_AotClimbsFound, g_AotMap, g_AotClimbsCut);
    }
}

// The next areas: their links that are too high go on the list.
void FindAotClimbs()
{
    any row[NavArea_Block];
    any other[NavArea_Block];
    int climb[3];
    int link[2];
    int last = g_AotClimbNext + AOT_CLIMB_AREAS;
    if (last > g_AotExitNav.Length)
    {
        last = g_AotExitNav.Length;
    }
    for (; g_AotClimbNext < last; g_AotClimbNext++)
    {
        g_AotExitNav.GetArray(g_AotClimbNext, row, NavArea_Block);
        int end = row[NavArea_Link] + row[NavArea_Links];
        for (int index = row[NavArea_Link]; index < end; index++)
        {
            g_AotExitNavLinks.GetArray(index, link, 2);
            if (link[0] == -1)
            {
                continue;
            }
            g_AotExitNav.GetArray(link[0], other, NavArea_Block);
            if (IsAotClimbTooHigh(GetAotLinkRise(row, other, link[1])))
            {
                climb[0] = g_AotClimbNext;
                climb[1] = link[0];
                climb[2] = link[1];
                g_AotClimbs.PushArray(climb, 3);
                g_AotClimbsFound++;
            }
        }
    }
}

// The last link on the list: out of the game's mesh when there is another way.
void CutAotClimb()
{
    int climb[3];
    int last = g_AotClimbs.Length - 1;
    g_AotClimbs.GetArray(last, climb, 3);
    g_AotClimbs.Erase(last);
    float rooms[AOT_CLIMB_ROOMS][AOT_CLIMB_ROOM];
    int count = ReadAotClimbRooms(rooms);
    float around = MeasureAotClimbAround(g_AotExitNav, g_AotExitNavLinks, climb[0], climb[1], rooms, count);
    int from = g_AotExitNav.Get(climb[0], NavArea_Id);
    int to = g_AotExitNav.Get(climb[1], NavArea_Id);
    int cut;
    if (around >= 0.0)
    {
        char code[320];
        FormatEx(code, sizeof(code), "local a=NavMesh.GetNavAreaByID(%d),b=NavMesh.GetNavAreaByID(%d);if(a&&b&&a.IsConnected(b,%d)){a.Disconnect(b);if(!a.IsConnected(b,%d))NetProps.SetPropInt(self,\"m_iHealth\",1)}",
            from, to, climb[2], climb[2]);
        cut = AskAotNavMesh(code);
    }
    g_AotClimbsCut += cut;
    AotTrace("aot_nav_climb_link", "from=%d to=%d around=%.0f cut=%d", from, to, around, cut);
}

// The map's spawn rooms, of either team, as boxes.
int ReadAotClimbRooms(float rooms[AOT_CLIMB_ROOMS][AOT_CLIMB_ROOM])
{
    int count;
    int entity = -1;
    while (count < AOT_CLIMB_ROOMS && (entity = FindEntityByClassname(entity, "func_respawnroom")) != -1)
    {
        float origin[3];
        float mins[3];
        float maxs[3];
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
        GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
        GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
        for (int axis = 0; axis < 3; axis++)
        {
            rooms[count][axis] = origin[axis] + mins[axis] - AOT_EXIT_ROOM_MARGIN;
            rooms[count][axis + 3] = origin[axis] + maxs[axis] + AOT_EXIT_ROOM_MARGIN;
        }
        count++;
    }
    return count;
}