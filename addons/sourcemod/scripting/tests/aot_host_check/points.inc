// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_POINTS_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_POINTS_INCLUDED

// Host check: what the objective resource says about the control points, and
// where the robots are, every PLAY_POINTS_EVERY seconds of the play phase, so
// a map where the robots never reach a point shows why:
//   [HOSTCHECK] POINTS map=<map> t=<s> n=<points> base_red=<i> base_blu=<i> marker=<x,y,z|none>
//     then per point: i=<index> owner=<team> red=<can cap> blu=<can cap> locked=<0|1> prev_blu=<a,b,c> prev_red=<a,b,c>
//   [HOSTCHECK] CPENT map=<map> name=<name> index=<i> owner=<team> default=<team>  (every team_control_point)
//   [HOSTCHECK] BOT map=<map> t=<s> team=<team> class=<n> at=<x,y,z>  (robots, at most 12)

#define PLAY_POINTS_EVERY 20

void DumpPoints(int tick)
{
    if (tick % PLAY_POINTS_EVERY != 1)
    {
        return;
    }
    char map[64];
    GetCurrentMap(map, sizeof(map));
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (resource == -1)
    {
        PrintToServer("[HOSTCHECK] POINTS map=%s t=%d no objective resource", map, tick);
        return;
    }
    int count = GetEntProp(resource, Prop_Send, "m_iNumControlPoints");
    char marker[48] = "none";
    int flag = -1;
    char name[64];
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        GetEntPropString(flag, Prop_Data, "m_iName", name, sizeof(name));
        if (StrEqual(name, "aot_robot_marker"))
        {
            float at[3];
            GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", at);
            FormatEx(marker, sizeof(marker), "%.0f,%.0f,%.0f", at[0], at[1], at[2]);
        }
    }
    PrintToServer("[HOSTCHECK] POINTS map=%s t=%d n=%d base_red=%d base_blu=%d marker=%s", map, tick, count,
        GetEntProp(resource, Prop_Send, "m_iBaseControlPoints", _, 2), GetEntProp(resource, Prop_Send, "m_iBaseControlPoints", _, 3), marker);
    for (int index = 0; index < count && index < 8; index++)
    {
        PrintToServer("[HOSTCHECK] POINTS map=%s i=%d owner=%d red=%d blu=%d locked=%d prev_blu=%d,%d,%d prev_red=%d,%d,%d", map, index,
            GetEntProp(resource, Prop_Send, "m_iOwner", _, index),
            GetEntProp(resource, Prop_Send, "m_bTeamCanCap", _, index + 2 * 8),
            GetEntProp(resource, Prop_Send, "m_bTeamCanCap", _, index + 3 * 8),
            GetEntProp(resource, Prop_Send, "m_bCPLocked", _, index),
            GetEntProp(resource, Prop_Send, "m_iPreviousPoints", _, 0 + index * 3 + 3 * 24),
            GetEntProp(resource, Prop_Send, "m_iPreviousPoints", _, 1 + index * 3 + 3 * 24),
            GetEntProp(resource, Prop_Send, "m_iPreviousPoints", _, 2 + index * 3 + 3 * 24),
            GetEntProp(resource, Prop_Send, "m_iPreviousPoints", _, 0 + index * 3 + 2 * 24),
            GetEntProp(resource, Prop_Send, "m_iPreviousPoints", _, 1 + index * 3 + 2 * 24),
            GetEntProp(resource, Prop_Send, "m_iPreviousPoints", _, 2 + index * 3 + 2 * 24));
    }
    if (tick == 1)
    {
        int point = -1;
        while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
        {
            GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
            PrintToServer("[HOSTCHECK] CPENT map=%s name=%s index=%d owner=%d default=%d", map, name,
                GetEntProp(point, Prop_Data, "m_iPointIndex"), GetEntProp(point, Prop_Send, "m_iTeamNum"), GetEntProp(point, Prop_Data, "m_iDefaultOwner"));
        }
    }
    if (tick == 1 || tick == 61)
    {
        DumpTimersAndGates(map, tick);
    }
    int shown;
    for (int client = 1; client <= MaxClients && shown < 12; client++)
    {
        if (!IsClientInGame(client) || !IsFakeClient(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        float at[3];
        GetClientAbsOrigin(client, at);
        PrintToServer("[HOSTCHECK] BOT map=%s t=%d team=%d class=%d at=%.0f,%.0f,%.0f", map, tick, GetClientTeam(client), GetEntProp(client, Prop_Send, "m_iClass"), at[0], at[1], at[2]);
        shown++;
    }
}

// The map's round timers and the doors near the first robot, so a map where
// the robots stand at a shut gate shows which timer should have opened it:
//   [HOSTCHECK] TIMER map=<map> t=<s> name=<name> state=<0 setup|1 normal> disabled=<0|1> paused=<0|1> setup=<s> left=<s>
//   [HOSTCHECK] DOOR map=<map> t=<s> class=<class> name=<name> state=<toggle state> dist=<units>
void DumpTimersAndGates(const char[] map, int tick)
{
    char name[64];
    PrintToServer("[HOSTCHECK] TIMER map=%s t=%d insetup=%d roundstate=%d", map, tick, GameRules_GetProp("m_bInSetup"), view_as<int>(GameRules_GetRoundState()));
    int timer = -1;
    while ((timer = FindEntityByClassname(timer, "team_round_timer")) != -1)
    {
        GetEntPropString(timer, Prop_Data, "m_iName", name, sizeof(name));
        bool paused = GetEntProp(timer, Prop_Send, "m_bTimerPaused") != 0;
        float left = paused ? GetEntPropFloat(timer, Prop_Send, "m_flTimeRemaining") : GetEntPropFloat(timer, Prop_Send, "m_flTimerEndTime") - GetGameTime();
        PrintToServer("[HOSTCHECK] TIMER map=%s t=%d name=%s state=%d disabled=%d paused=%d setup=%d left=%.0f", map, tick, name,
            GetEntProp(timer, Prop_Send, "m_nState"), GetEntProp(timer, Prop_Send, "m_bIsDisabled"), paused,
            GetEntProp(timer, Prop_Send, "m_nSetupTimeLength"), left);
    }
    int robot = 0;
    for (int client = 1; client <= MaxClients && robot == 0; client++)
    {
        if (IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client))
        {
            robot = client;
        }
    }
    if (robot == 0)
    {
        return;
    }
    float from[3];
    GetClientAbsOrigin(robot, from);
    static const char classes[][] = {"func_door", "func_door_rotating", "func_brush", "func_respawnroomvisualizer"};
    for (int c = 0; c < sizeof(classes); c++)
    {
        int entity = -1;
        while ((entity = FindEntityByClassname(entity, classes[c])) != -1)
        {
            float at[3];
            GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", at);
            float mins[3], maxs[3];
            GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
            GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
            for (int k = 0; k < 3; k++)
            {
                at[k] += (mins[k] + maxs[k]) / 2.0;
            }
            float dist = GetVectorDistance(at, from);
            if (dist > 1200.0)
            {
                continue;
            }
            GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
            int state = HasEntProp(entity, Prop_Data, "m_toggle_state") ? GetEntProp(entity, Prop_Data, "m_toggle_state") : -1;
            int solid = GetEntProp(entity, Prop_Send, "m_nSolidType");
            PrintToServer("[HOSTCHECK] DOOR map=%s t=%d class=%s name=%s state=%d solid=%d team=%d dist=%.0f", map, tick, classes[c], name, state, solid,
                GetEntProp(entity, Prop_Send, "m_iTeamNum"), dist);
        }
    }
}
