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
