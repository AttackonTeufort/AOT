// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_OBJECTIVE_INFO_INCLUDED
    #endinput
#endif
#define _AOT_OBJECTIVE_INFO_INCLUDED

// AOT: the map's objective, for other plugins (AOT_GetObjective,
// AOT_OnObjectiveChanged in include/aot.inc) and for anything that reads
// cvars over RCON (aot_objective, read-only). On an AOT map TF2's game rules
// say Mann vs. Machine, so a plugin that goes by them offers bomb tasks on a
// payload map, where there is no bomb. This tells it what the map is played
// for, from the mode read from the map's entities (map_mode.inc), refined at
// each round start (map_mode_round.inc). Logged once for each change:
//   AOT: the objective on <map> is <name> (<mode>, <an AOT map|an mvm_ map|...>)
// Included from aot.sp, after map_mode.inc.

#define AOT_OBJECTIVE_NONE 0
#define AOT_OBJECTIVE_BOMB 1
#define AOT_OBJECTIVE_FLAG 2
#define AOT_OBJECTIVE_PAYLOAD 3
#define AOT_OBJECTIVE_POINTS 4
#define AOT_OBJECTIVE_HILL 5
#define AOT_OBJECTIVE_PLAYERS 6

// The names, by AOT_Objective, as in aot_objective.
char g_AotObjectiveNames[][] = { "none", "bomb", "flag", "payload", "points", "hill", "players" };

int g_AotObjective = AOT_OBJECTIVE_NONE;
ConVar g_CvarAotObjective;
GlobalForward g_AotObjectiveForward;
bool g_AotObjectiveSetting;

void InitAotObjectiveInfo()
{
    g_CvarAotObjective = CreateConVar("aot_objective", "none", "Read-only: what this map is played for (none, bomb, flag, payload, points, hill, players)", FCVAR_DONTRECORD);
    g_CvarAotObjective.AddChangeHook(OnAotObjectiveCvarChanged);
    g_AotObjectiveForward = new GlobalForward("AOT_OnObjectiveChanged", ET_Ignore, Param_Cell, Param_String);
}

// Only AOT sets it: anything else is put back.
public void OnAotObjectiveCvarChanged(ConVar convar, const char[] oldValue, const char[] newValue)
{
    if (!g_AotObjectiveSetting && !StrEqual(newValue, g_AotObjectiveNames[g_AotObjective]))
    {
        g_AotObjectiveSetting = true;
        convar.SetString(g_AotObjectiveNames[g_AotObjective]);
        g_AotObjectiveSetting = false;
    }
}

// The objective of a map of this mode (AOT_MAPMODE_), on an AOT map or not.
// A map that is not an AOT map has none, unless it is an mvm_ map.
int DecideAotObjective(int mode, bool aot)
{
    if (mode == AOT_MAPMODE_MVM)
    {
        return AOT_OBJECTIVE_BOMB;
    }
    if (!aot)
    {
        return AOT_OBJECTIVE_NONE;
    }
    switch (mode)
    {
        case AOT_MAPMODE_CTF, AOT_MAPMODE_SD:
        {
            return AOT_OBJECTIVE_FLAG;
        }
        case AOT_MAPMODE_PAYLOAD, AOT_MAPMODE_RACE:
        {
            return AOT_OBJECTIVE_PAYLOAD;
        }
        case AOT_MAPMODE_CP, AOT_MAPMODE_AD, AOT_MAPMODE_TC:
        {
            return AOT_OBJECTIVE_POINTS;
        }
        case AOT_MAPMODE_KOTH:
        {
            return AOT_OBJECTIVE_HILL;
        }
    }
    return AOT_OBJECTIVE_PLAYERS;
}

// After the map's mode is read or a round refines it, and at map end (none).
void UpdateAotObjective(bool ending = false)
{
    int mode = ending ? AOT_MAPMODE_UNKNOWN : GetAotMapMode();
    int objective = ending ? AOT_OBJECTIVE_NONE : DecideAotObjective(mode, g_AotPlanned);
    if (objective == g_AotObjective)
    {
        return;
    }
    g_AotObjective = objective;
    char name[16];
    strcopy(name, sizeof(name), g_AotObjectiveNames[objective]);
    if (g_CvarAotObjective != null)
    {
        g_AotObjectiveSetting = true;
        g_CvarAotObjective.SetString(name);
        g_AotObjectiveSetting = false;
    }
    if (!ending)
    {
        char modeName[32];
        GetAotMapModeName(mode, modeName, sizeof(modeName));
        LogMessage("AOT: the objective on %s is %s (%s, %s)", g_AotMap, name, modeName,
            g_AotPlanned ? "an AOT map" : mode == AOT_MAPMODE_MVM ? "an mvm_ map" : "not an AOT map");
    }
    AotTrace("objective", "map=%s objective=%s mode=%d aot=%d", g_AotMap, name, mode, g_AotPlanned ? 1 : 0);
    Call_StartForward(g_AotObjectiveForward);
    Call_PushCell(objective);
    Call_PushString(name);
    Call_Finish();
}
