// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_LOCKED_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_LOCKED_INCLUDED

// The AOT host check: no control point can be captured until the wave begins
// (aot/point_lock.inc, #107). Every second without a wave the points that do
// not show as locked are counted. Before wave 1 the stand-in is put on a point
// its team could take, LOCKED_TRIES times, and nothing may be captured. AOT keeps
// BLU in its spawn room then (aot_blu_spawn_hold), so that is off for each try. And
// LOCKED_SETTLE seconds into each wave every point must show its own lock again.
//   [HOSTCHECK] LOCKED map=<map> points=<count> first=<open before wave 1>
//               between=<open before a later wave> stood=<times on the point>
//               took=<times it was being captured> wrong=<points of a running
//               wave that do not show their own lock>
// -1: that moment did not come. Included from won.inc.

#define LOCKED_TRIES 5
// Seconds for the round to say who may capture what: on a map that has just
// loaded no team may capture anything until its first round start.
#define LOCKED_WAIT 20
#define LOCKED_LOOK 0.4
#define LOCKED_SETTLE 3

int g_LockedPoints;
int g_LockedFirst;
int g_LockedBetween;
int g_LockedTried;
int g_LockedWaited;
int g_LockedStood;
int g_LockedTook;
int g_LockedWrong;
int g_LockedIdle;
// Open a second ago: a round start opens them for less than that.
int g_LockedLast;
int g_LockedPlayed;
int g_LockedArea;

// Off, AOT lets go of a BLU player outside its room until that player's next spawn.
void HoldLockedSpawn(bool hold)
{
    ConVar spawnHold = FindConVar("aot_blu_spawn_hold");
    if (spawnHold != null)
    {
        spawnHold.BoolValue = hold;
    }
}

void ResetLocked()
{
    HoldLockedSpawn(true);
    g_LockedPoints = 0;
    g_LockedFirst = -1;
    g_LockedBetween = -1;
    g_LockedTried = 0;
    g_LockedWaited = 0;
    g_LockedStood = 0;
    g_LockedTook = 0;
    g_LockedWrong = -1;
    g_LockedIdle = 0;
    g_LockedLast = 0;
    g_LockedPlayed = 0;
    CreateTimer(1.0, Timer_Locked, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

// mvm_ maps keep TF2's own rules for their gates.
bool HasLockedPoints(int resource)
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    return resource != -1 && strncmp(map, "mvm_", 4) != 0 && GetEntProp(resource, Prop_Send, "m_iNumControlPoints") > 0;
}

public Action Timer_Locked(Handle timer)
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (!g_Mission || !HasLockedPoints(resource))
    {
        return Plugin_Continue;
    }
    bool played = GameRules_GetRoundState() == RoundState_RoundRunning && !GetEntProp(resource, Prop_Send, "m_bMannVsMachineBetweenWaves");
    g_LockedIdle = played ? 0 : g_LockedIdle + 1;
    g_LockedPlayed = played ? g_LockedPlayed + 1 : 0;
    g_LockedPoints = GetEntProp(resource, Prop_Send, "m_iNumControlPoints");
    if (g_LockedIdle >= LOCKED_SETTLE)
    {
        int open;
        for (int index = 0; index < g_LockedPoints; index++)
        {
            open += GetEntProp(resource, Prop_Send, "m_bCPLocked", _, index) ? 0 : 1;
        }
        int now = open;
        open = now < g_LockedLast ? now : g_LockedLast;
        g_LockedLast = now;
        if (g_Wave)
        {
            g_LockedBetween = open > g_LockedBetween ? open : g_LockedBetween;
        }
        else
        {
            g_LockedFirst = open > g_LockedFirst ? open : g_LockedFirst;
        }
    }
    if (g_LockedPlayed == LOCKED_SETTLE)
    {
        g_LockedWrong = (g_LockedWrong == -1 ? 0 : g_LockedWrong) + CountWrongLocks(resource);
    }
    return Plugin_Continue;
}

int CountWrongLocks(int resource)
{
    int wrong;
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
        if (index >= 0 && index < g_LockedPoints
            && (GetEntProp(point, Prop_Data, "m_bLocked") != 0) != (GetEntProp(resource, Prop_Send, "m_bCPLocked", _, index) != 0))
        {
            wrong++;
        }
    }
    return wrong;
}

// Each second before wave 1; true while the stand-in still tries, and does
// not ready up.
bool LockedTries(int standIn)
{
    if (standIn <= 0 || g_LockedTried >= LOCKED_TRIES || !IsPlayerAlive(standIn))
    {
        return false;
    }
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    // AOT counts BLU's gates before wave 1 only while it holds BLU (freed.inc).
    if (HasLockedPoints(resource) && IsAttackMode() && g_FreedFirst[0] == -1 && ++g_LockedWaited < LOCKED_WAIT)
    {
        return true;
    }
    int area = HasLockedPoints(resource) ? FindLockedArea(resource, GetClientTeam(standIn)) : -1;
    if (area == -1)
    {
        if (HasLockedPoints(resource) && ++g_LockedWaited < LOCKED_WAIT)
        {
            return true;
        }
        PrintToServer("[HOSTCHECK] LOCKTRY try=%d area=-1 waited=%d", g_LockedTried, g_LockedWaited);
        g_LockedTried = LOCKED_TRIES;
        return false;
    }
    g_LockedTried++;
    g_LockedArea = EntIndexToEntRef(area);
    float at[3];
    float mins[3];
    float maxs[3];
    GetLockedBox(area, mins, maxs);
    for (int axis = 0; axis < 3; axis++)
    {
        at[axis] = (mins[axis] + maxs[axis]) / 2.0;
    }
    HoldLockedSpawn(false);
    TeleportEntity(standIn, at, NULL_VECTOR, {0.0, 0.0, 0.0});
    CreateTimer(LOCKED_LOOK, Timer_LockedLook, _, TIMER_FLAG_NO_MAPCHANGE);
    return true;
}

public Action Timer_LockedLook(Handle timer)
{
    HoldLockedSpawn(true);
    int standIn = StandIn();
    int area = EntRefToEntIndex(g_LockedArea);
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (standIn <= 0 || area == INVALID_ENT_REFERENCE || resource == -1)
    {
        return Plugin_Stop;
    }
    float at[3];
    float mins[3];
    float maxs[3];
    GetClientAbsOrigin(standIn, at);
    GetLockedBox(area, mins, maxs);
    if (at[0] > mins[0] && at[0] < maxs[0] && at[1] > mins[1] && at[1] < maxs[1] && at[2] > mins[2] - 83.0 && at[2] < maxs[2])
    {
        g_LockedStood++;
    }
    PrintToServer("[HOSTCHECK] LOCKTRY try=%d area=%d alive=%d stood=%d at=%.0f,%.0f,%.0f box=%.0f,%.0f,%.0f..%.0f,%.0f,%.0f",
        g_LockedTried, area, IsPlayerAlive(standIn), g_LockedStood, at[0], at[1], at[2], mins[0], mins[1], mins[2], maxs[0], maxs[1], maxs[2]);
    for (int index = 0; index < GetEntProp(resource, Prop_Send, "m_iNumControlPoints"); index++)
    {
        if (GetEntProp(resource, Prop_Send, "m_iCappingTeam", _, index) == GetClientTeam(standIn))
        {
            g_LockedTook++;
            break;
        }
    }
    if (g_LockedTried >= LOCKED_TRIES)
    {
        TF2_RespawnPlayer(standIn);
    }
    return Plugin_Stop;
}

void GetLockedBox(int area, float mins[3], float maxs[3])
{
    float origin[3];
    GetEntPropVector(area, Prop_Data, "m_vecAbsOrigin", origin);
    GetEntPropVector(area, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(area, Prop_Send, "m_vecMaxs", maxs);
    AddVectors(mins, origin, mins);
    AddVectors(maxs, origin, maxs);
}

// The capture area of a point this team can take first: a neutral one, else
// one next to a point it owns, else any it may capture.
int FindLockedArea(int resource, int team)
{
    int best = -1;
    int bestRank = 3;
    char wanted[64];
    char name[64];
    int area = -1;
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
    {
        GetEntPropString(area, Prop_Data, "m_iszCapPointName", wanted, sizeof(wanted));
        if (wanted[0] == '\0' || GetEntProp(area, Prop_Data, "m_bDisabled"))
        {
            continue;
        }
        int point = -1;
        while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
        {
            GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
            int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
            if (!StrEqual(name, wanted, false) || index < 0 || index >= 8 || GetEntProp(point, Prop_Data, "m_bLocked"))
            {
                continue;
            }
            int rank = RankLockedPoint(resource, index, team);
            if (rank < bestRank)
            {
                best = area;
                bestRank = rank;
            }
        }
    }
    return best;
}

int RankLockedPoint(int resource, int index, int team)
{
    int owner = GetEntProp(resource, Prop_Send, "m_iOwner", _, index);
    if (owner == team || !GetEntProp(resource, Prop_Send, "m_bTeamCanCap", _, index + team * 8))
    {
        return 3;
    }
    if (owner < view_as<int>(TFTeam_Red))
    {
        return 0;
    }
    bool beside = (index > 0 && GetEntProp(resource, Prop_Send, "m_iOwner", _, index - 1) == team)
        || (index < 7 && GetEntProp(resource, Prop_Send, "m_iOwner", _, index + 1) == team);
    return beside ? 1 : 2;
}

void PrintLocked(const char[] map)
{
    if (g_LockedPoints > 0)
    {
        PrintToServer("[HOSTCHECK] LOCKED map=%s points=%d first=%d between=%d stood=%d took=%d wrong=%d",
            map, g_LockedPoints, g_LockedFirst, g_LockedBetween, g_LockedStood, g_LockedTook, g_LockedWrong);
    }
}
