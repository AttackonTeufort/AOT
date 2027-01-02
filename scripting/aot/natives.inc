// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_NATIVES_INCLUDED
    #endinput
#endif
#define _AOT_NATIVES_INCLUDED

// AOT: the natives of include/aot.inc. Each one is documented there.
// Included from aot.sp.

void RegisterAotNatives()
{
    CreateNative("AOT_IsActive", Native_AotIsActive);
    CreateNative("AOT_IsAotMap", Native_AotIsAotMap);
    CreateNative("AOT_GetMission", Native_AotGetMission);
    CreateNative("AOT_LoadMission", Native_AotLoadMission);
    CreateNative("AOT_RestartWave", Native_AotRestartWave);
    CreateNative("AOT_GetMapMissionCount", Native_AotGetMapMissionCount);
    CreateNative("AOT_GetMapMission", Native_AotGetMapMission);
    CreateNative("AOT_GetMode", Native_AotGetMode);
    CreateNative("AOT_SetMode", Native_AotSetMode);
    CreateNative("AOT_GetHumanTeam", Native_AotGetHumanTeam);
    CreateNative("AOT_IsBluHuman", Native_AotIsBluHuman);
    CreateNative("AOT_IsMissionBot", Native_AotIsMissionBot);
    CreateNative("AOT_GetCatalogCount", Native_AotGetCatalogCount);
    CreateNative("AOT_GetCatalogMission", Native_AotGetCatalogMission);
    CreateNative("AOT_GetCatalogLabel", Native_AotGetCatalogLabel);
    CreateNative("AOT_GetCatalogTier", Native_AotGetCatalogTier);
    CreateNative("AOT_GetCatalogSource", Native_AotGetCatalogSource);
    CreateNative("AOT_GetCatalogMap", Native_AotGetCatalogMap);
    CreateNative("AOT_GetCatalogWaves", Native_AotGetCatalogWaves);
    CreateNative("AOT_GetCatalogRobots", Native_AotGetCatalogRobots);
    CreateNative("AOT_GetCatalogTanks", Native_AotGetCatalogTanks);
    CreateNative("AOT_FindCatalogMission", Native_AotFindCatalogMission);
    CreateNative("AOT_IsMissionOnMap", Native_AotIsMissionOnMap);
    CreateNative("AOT_GetObjective", Native_AotGetObjective);
}

public any Native_AotGetObjective(Handle plugin, int numParams)
{
    int maxlen = GetNativeCell(2);
    if (maxlen > 0)
    {
        SetNativeString(1, g_AotObjectiveNames[g_AotObjective], maxlen);
    }
    return g_AotObjective;
}

public any Native_AotGetMode(Handle plugin, int numParams)
{
    return GetAotMode();
}

public any Native_AotSetMode(Handle plugin, int numParams)
{
    int mode = GetNativeCell(1);
    if (mode < AOT_MODE_DEFEND || mode > AOT_MODE_TEAM)
    {
        return ThrowNativeError(SP_ERROR_PARAM, "AOT: mode %d is not an AOT_Mode", mode);
    }
    RequestAotMode(mode);
    return 0;
}

public any Native_AotGetHumanTeam(Handle plugin, int numParams)
{
    return g_AotMode == AOT_MODE_TEAM ? g_AotHumanSide : 0;
}

public any Native_AotIsBluHuman(Handle plugin, int numParams)
{
    return IsAotBluHuman(GetNativeCell(1));
}

public any Native_AotIsMissionBot(Handle plugin, int numParams)
{
    return IsAotMvmGame() && IsAotMissionBot(GetNativeCell(1));
}

public any Native_AotIsActive(Handle plugin, int numParams)
{
    return g_AotPlanned;
}

public any Native_AotIsAotMap(Handle plugin, int numParams)
{
    char raw[PLATFORM_MAX_PATH];
    GetNativeString(1, raw, sizeof(raw));
    char map[PLATFORM_MAX_PATH];
    NormalizeAotMapName(raw, map, sizeof(map));
    return IsAotMapName(map);
}

public any Native_AotGetMission(Handle plugin, int numParams)
{
    int maxlen = GetNativeCell(2);
    SetNativeString(1, g_AotPlanned ? g_AotPopfile : "", maxlen);
    return g_AotPlanned && g_AotPopfile[0] != '\0';
}

public any Native_AotLoadMission(Handle plugin, int numParams)
{
    char popfile[AOT_MAX_MISSION];
    GetNativeString(1, popfile, sizeof(popfile));
    TrimString(popfile);
    if (!LoadAotMission(popfile))
    {
        return false;
    }
    // As for an admin's switch: an older vote does not replace this mission.
    CancelAotMissionVote();
    return true;
}

public any Native_AotRestartWave(Handle plugin, int numParams)
{
    char name[PLATFORM_MAX_PATH];
    GetPluginFilename(plugin, name, sizeof(name));
    return RestartAotWave(name);
}

// The missions the file of the map a native names lists. The caller deletes
// the list.
ArrayList GetAotNativeMapMissions(int param)
{
    char raw[PLATFORM_MAX_PATH];
    GetNativeString(param, raw, sizeof(raw));
    char map[PLATFORM_MAX_PATH];
    NormalizeAotMapName(raw, map, sizeof(map));
    ArrayList missions = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    GetAotMapMissions(map, missions);
    return missions;
}

public any Native_AotGetMapMissionCount(Handle plugin, int numParams)
{
    ArrayList missions = GetAotNativeMapMissions(1);
    int count = missions.Length;
    delete missions;
    return count;
}

public any Native_AotGetMapMission(Handle plugin, int numParams)
{
    ArrayList missions = GetAotNativeMapMissions(1);
    int index = GetNativeCell(2);
    char mission[AOT_MAX_MISSION];
    bool found = index >= 0 && index < missions.Length;
    if (found)
    {
        missions.GetString(index, mission, sizeof(mission));
    }
    delete missions;
    SetNativeString(3, mission, GetNativeCell(4));
    return found;
}

// ---- the mission catalogue (mission_catalog.inc) -----------------------------------

public any Native_AotGetCatalogCount(Handle plugin, int numParams)
{
    return GetAotCatalogCount();
}

// The catalogue entry at the index a native names. Out of range the entry
// stays as declared, empty.
bool GetAotNativeCatalogEntry(AotCatalogEntry entry)
{
    return GetAotCatalogEntry(GetNativeCell(1), entry);
}

public any Native_AotGetCatalogMission(Handle plugin, int numParams)
{
    AotCatalogEntry entry;
    bool found = GetAotNativeCatalogEntry(entry);
    SetNativeString(2, entry.name, GetNativeCell(3));
    return found;
}

public any Native_AotGetCatalogLabel(Handle plugin, int numParams)
{
    AotCatalogEntry entry;
    bool found = GetAotNativeCatalogEntry(entry);
    SetNativeString(2, entry.label, GetNativeCell(3));
    return found;
}

public any Native_AotGetCatalogTier(Handle plugin, int numParams)
{
    AotCatalogEntry entry;
    bool found = GetAotNativeCatalogEntry(entry);
    SetNativeString(2, entry.tier, GetNativeCell(3));
    return found;
}

public any Native_AotGetCatalogSource(Handle plugin, int numParams)
{
    AotCatalogEntry entry;
    bool found = GetAotNativeCatalogEntry(entry);
    SetNativeString(2, entry.source, GetNativeCell(3));
    return found;
}

public any Native_AotGetCatalogMap(Handle plugin, int numParams)
{
    AotCatalogEntry entry;
    bool found = GetAotNativeCatalogEntry(entry);
    SetNativeString(2, entry.map, GetNativeCell(3));
    return found;
}

public any Native_AotGetCatalogWaves(Handle plugin, int numParams)
{
    AotCatalogEntry entry;
    return GetAotNativeCatalogEntry(entry) ? entry.waves : -1;
}

public any Native_AotGetCatalogRobots(Handle plugin, int numParams)
{
    AotCatalogEntry entry;
    return GetAotNativeCatalogEntry(entry) ? entry.robots : -1;
}

public any Native_AotGetCatalogTanks(Handle plugin, int numParams)
{
    AotCatalogEntry entry;
    return GetAotNativeCatalogEntry(entry) ? entry.tanks : -1;
}

public any Native_AotFindCatalogMission(Handle plugin, int numParams)
{
    char mission[AOT_MAX_MISSION];
    GetNativeString(1, mission, sizeof(mission));
    TrimString(mission);
    return FindAotCatalogMission(mission);
}

public any Native_AotIsMissionOnMap(Handle plugin, int numParams)
{
    char mission[AOT_MAX_MISSION];
    GetNativeString(1, mission, sizeof(mission));
    TrimString(mission);
    char raw[PLATFORM_MAX_PATH];
    GetNativeString(2, raw, sizeof(raw));
    char map[PLATFORM_MAX_PATH];
    NormalizeAotMapName(raw, map, sizeof(map));
    return IsAotMissionOnMap(mission, map);
}
