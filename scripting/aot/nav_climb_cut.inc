// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_NAV_CLIMB_CUT_INCLUDED
    #endinput
#endif
#define _AOT_NAV_CLIMB_CUT_INCLUDED

// AOT: robots do not walk to a wall they cannot get up (#141).
// Once on every map AOT runs, the links of the mesh that are too high for a
// robot's jump, or where the map is in the way of the jump (#142), and that TF2
// plans ways over all the same (nav_climb.inc), are taken out of the mesh in the
// game, so the robots walk around. Only where there is another way near: else
// the link stays, as a robot with no way at all stands still in its spawn room,
// and one at a wall is put past it (stuck_field.inc). The map's files stay as
// they are.
// The work is spread over frames. Included from aot.sp, after stuck_exits.inc.

#include "nav_climb.inc"

// Areas looked at in one frame, and seconds between looks for a mesh.
#define AOT_CLIMB_AREAS 100
#define AOT_CLIMB_WAIT 1.0
// Ways up tried with a robot's box in one frame: it stops after the area that
// reaches this.
#define AOT_CLIMB_TRIES 4
// A robot's box in a jump, crouched: half its width and its height.
#define AOT_CLIMB_HALF 24.0
#define AOT_CLIMB_TALL 62.0
// The jump is tried at heights this far apart, and at places up to this much
// nearer to the middle of the edge, as robots slide along a wall.
#define AOT_CLIMB_LOWER 8.0
#define AOT_CLIMB_NUDGE 8.0
#define AOT_CLIMB_NUDGES 2
#define AOT_CLIMB_ROOMS 32

// The next area to look at; -1 before the mesh is there.
int g_AotClimbNext = -1;
bool g_AotClimbDone;
float g_NextAotClimbAt;
// The links no robot gets up: [area row, area row, direction, whether something
// is in the way]. Null before the areas are looked at.
ArrayList g_AotClimbs;
// Those with something in the way, as rows of the mesh's links.
ArrayList g_AotClimbWalls;
int g_AotClimbsFound;
int g_AotClimbsCut;

// On every map start and end: the game reads the mesh again with the map.
void ResetAotNavClimb()
{
    delete g_AotClimbs;
    delete g_AotClimbWalls;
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
        delete g_AotClimbWalls;
        g_AotClimbs = new ArrayList(4);
        g_AotClimbWalls = new ArrayList();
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
    AotTrace("aot_nav_climb", "areas=%d found=%d walls=%d cut=%d", g_AotExitNav.Length, g_AotClimbsFound, g_AotClimbWalls.Length, g_AotClimbsCut);
    delete g_AotClimbs;
    delete g_AotClimbWalls;
    g_AotClimbDone = true;
    if (g_AotClimbsFound > 0)
    {
        LogMessage("AOT: %d of the ways up on %s are a little too high for a robot's jump or have something in the way; %d of them have another way near and are closed to robots", g_AotClimbsFound, g_AotMap, g_AotClimbsCut);
    }
}

// The next areas: their links that no robot gets up go on the list.
void FindAotClimbs()
{
    any row[NavArea_Block];
    any other[NavArea_Block];
    int climb[4];
    int link[2];
    int tries;
    int last = g_AotClimbNext + AOT_CLIMB_AREAS;
    if (last > g_AotExitNav.Length)
    {
        last = g_AotExitNav.Length;
    }
    for (; g_AotClimbNext < last && tries < AOT_CLIMB_TRIES; g_AotClimbNext++)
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
            float rise = GetAotLinkRise(row, other, link[1]);
            bool wall;
            if (IsAotClimbAJump(rise))
            {
                tries++;
                wall = IsAotClimbBlocked(row, other, link[1]);
            }
            if (wall || IsAotClimbTooHigh(rise))
            {
                climb[0] = g_AotClimbNext;
                climb[1] = link[0];
                climb[2] = link[1];
                climb[3] = wall;
                g_AotClimbs.PushArray(climb, 4);
                if (wall)
                {
                    g_AotClimbWalls.Push(index);
                }
                g_AotClimbsFound++;
            }
        }
    }
}

// Whether the map is in the way of a robot's jump on more than half of the edge
// two areas share. A robot goes over the edge where its way crosses it, which
// can be anywhere on it.
bool IsAotClimbBlocked(const any[] from, const any[] to, int direction)
{
    float low;
    float high;
    GetAotLinkSpan(from, to, direction, low, high);
    int places = CountAotClimbPlaces(high - low);
    int clear;
    for (int place = 0; place < places && clear * 2 < places; place++)
    {
        if (IsAotClimbClearAt(from, to, direction, low + (high - low) * float(place) / float(places - 1), (low + high) * 0.5))
        {
            clear++;
        }
    }
    return clear * 2 < places;
}

// Whether a robot's box gets over the edge at this place, at some height its
// jump reaches.
bool IsAotClimbClearAt(const any[] from, const any[] to, int direction, float place, float middle)
{
    float mins[3] = {-AOT_CLIMB_HALF, -AOT_CLIMB_HALF, 0.0};
    float maxs[3] = {AOT_CLIMB_HALF, AOT_CLIMB_HALF, AOT_CLIMB_TALL};
    float start[3];
    float end[3];
    for (int nudge = 0; nudge <= AOT_CLIMB_NUDGES; nudge++)
    {
        GetAotLinkEnds(from, to, direction, NudgeAotClimbPlace(place, middle, AOT_CLIMB_NUDGE * float(nudge)), start, end);
        float floor = start[2];
        float least = end[2] > floor + AOT_CLIMB_STEP ? end[2] : floor + AOT_CLIMB_STEP;
        for (float feet = floor + AOT_CLIMB_JUMP; feet >= least; feet -= AOT_CLIMB_LOWER)
        {
            start[2] = feet;
            end[2] = feet;
            TR_TraceHullFilter(start, end, mins, maxs, MASK_PLAYERSOLID, AotClimbTraceFilter);
            if (!TR_DidHit() && !TR_StartSolid())
            {
                return true;
            }
        }
    }
    return false;
}

// The map itself and its fixed props only: doors and gates open later.
bool AotClimbTraceFilter(int entity, int contentsMask)
{
    return entity < 1;
}

// The last link on the list: out of the game's mesh when there is another way.
void CutAotClimb()
{
    int climb[4];
    int last = g_AotClimbs.Length - 1;
    g_AotClimbs.GetArray(last, climb, 4);
    g_AotClimbs.Erase(last);
    float rooms[AOT_CLIMB_ROOMS][AOT_CLIMB_ROOM];
    int count = ReadAotClimbRooms(rooms);
    float around = MeasureAotClimbAround(g_AotExitNav, g_AotExitNavLinks, g_AotClimbWalls, climb[0], climb[1], rooms, count);
    int from = g_AotExitNav.Get(climb[0], NavArea_Id);
    int to = g_AotExitNav.Get(climb[1], NavArea_Id);
    int cut;
    if (around >= 0.0)
    {
        char code[320];
        // AotOld: the robots' way search reads the links again (robot_reach.inc).
        FormatEx(code, sizeof(code), "::AotOld<-Time();local a=NavMesh.GetNavAreaByID(%d),b=NavMesh.GetNavAreaByID(%d);if(a&&b&&a.IsConnected(b,%d)){a.Disconnect(b);if(!a.IsConnected(b,%d))NetProps.SetPropInt(self,\"m_iHealth\",1)}",
            from, to, climb[2], climb[2]);
        cut = AskAotNavMesh(code);
    }
    g_AotClimbsCut += cut;
    if (g_AotTraceForward != null && g_AotTraceForward.FunctionCount > 0)
    {
        char place[160];
        DescribeAotClimb(climb, place, sizeof(place));
        AotTrace("aot_nav_climb_link", "from=%d to=%d wall=%d around=%.0f cut=%d %s", from, to, climb[3], around, cut, place);
    }
}

// For the checks: where a link on the list is, how far it goes up, and what
// stops a robot's box at the middle of its edge at the top of the jump.
void DescribeAotClimb(const int climb[4], char[] text, int length)
{
    any row[NavArea_Block];
    any other[NavArea_Block];
    g_AotExitNav.GetArray(climb[0], row, NavArea_Block);
    g_AotExitNav.GetArray(climb[1], other, NavArea_Block);
    float low;
    float high;
    float start[3];
    float end[3];
    GetAotLinkSpan(row, other, climb[2], low, high);
    GetAotLinkEnds(row, other, climb[2], (low + high) * 0.5, start, end);
    float rise = end[2] - start[2];
    float ground = start[2];
    float mins[3] = {-AOT_CLIMB_HALF, -AOT_CLIMB_HALF, 0.0};
    float maxs[3] = {AOT_CLIMB_HALF, AOT_CLIMB_HALF, AOT_CLIMB_TALL};
    start[2] = ground + AOT_CLIMB_JUMP;
    end[2] = start[2];
    TR_TraceHullFilter(start, end, mins, maxs, MASK_PLAYERSOLID, AotClimbTraceFilter);
    char hit[64] = "nothing";
    if (TR_DidHit() || TR_StartSolid())
    {
        TR_GetSurfaceName(null, hit, sizeof(hit));
    }
    FormatEx(text, length, "at=%.0f,%.0f,%.0f rise=%.1f width=%.0f in=%d hit=%s", start[0], start[1], ground, rise, high - low, TR_StartSolid(), hit);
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