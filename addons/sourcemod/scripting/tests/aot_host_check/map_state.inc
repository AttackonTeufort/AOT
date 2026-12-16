// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_MAP_STATE_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_MAP_STATE_INCLUDED

// The AOT host check: what the current map and its map file show after the
// mission loaded and the admin commands ran. startMissions is how many
// missions the map's file listed when the mission loaded.
// Included from aot_host_check.sp.

int CountSpawnPoints(const char[] name)
{
    int count;
    int entity = -1;
    char target[64];
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        GetEntPropString(entity, Prop_Data, "m_iName", target, sizeof(target));
        count += StrEqual(target, name) ? 1 : 0;
    }
    return count;
}

// Whether the current map's file has a line that starts with name and holds
// value ("" for any value).
bool HasSpawnLine(const char[] map, const char[] name, const char[] value)
{
    char path[PLATFORM_MAX_PATH];
    char line[256];
    bool found;
    BuildPath(Path_SM, path, sizeof(path), "configs/aot/maps/%s.ini", map);
    File file = OpenFile(path, "r");
    while (file != null && !found && file.ReadLine(line, sizeof(line)))
    {
        found = strncmp(line, name, strlen(name)) == 0 && StrContains(line, value) != -1;
    }
    delete file;
    return found;
}

// After sm_aot_spawn rewrote the map's file: it still lists its missions and
// no temporary file of the write is left.
bool IsMapFileIntact(const char[] map, int startMissions)
{
    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), "configs/aot/maps/%s.ini.tmp", map);
    return AOT_GetMapMissionCount(map) >= startMissions && !FileExists(path);
}

// The map ran the first mission its file lists or, with none listed, the
// server's aot_default_mission. With that "random": any mission the map can
// run.
bool RanExpectedMission(const char[] map, const char[] mission, int startMissions)
{
    char expected[AOT_MAX_MISSION];
    ConVar fallback = FindConVar("aot_default_mission");
    if (fallback != null)
    {
        fallback.GetString(expected, sizeof(expected));
        if (StrEqual(expected, "random", false))
        {
            return mission[0] != '\0' && AOT_IsMissionOnMap(mission, map);
        }
    }
    if (startMissions == 0)
    {
        return fallback != null && StrEqual(expected, mission, false);
    }
    return AOT_GetMapMission(map, 0, expected, sizeof(expected)) && StrEqual(expected, mission, false);
}

// The mission file TF2 itself says it runs.
void GetRunningPopfile(char[] popfile, int maxlen)
{
    popfile[0] = '\0';
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (resource != -1)
    {
        GetEntPropString(resource, Prop_Send, "m_iszMvMPopfileName", popfile, maxlen);
    }
}
