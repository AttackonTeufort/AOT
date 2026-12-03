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
    CreateNative("AOT_GetMapMissionCount", Native_AotGetMapMissionCount);
    CreateNative("AOT_GetMapMission", Native_AotGetMapMission);
    CreateNative("AOT_GetMode", Native_AotGetMode);
    CreateNative("AOT_SetMode", Native_AotSetMode);
    CreateNative("AOT_IsBluHuman", Native_AotIsBluHuman);
    CreateNative("AOT_IsMissionBot", Native_AotIsMissionBot);
}

public any Native_AotGetMode(Handle plugin, int numParams)
{
    return GetAotMode();
}

public any Native_AotSetMode(Handle plugin, int numParams)
{
    int mode = GetNativeCell(1);
    if (mode < AOT_MODE_DEFEND || mode > AOT_MODE_MIXED)
    {
        return ThrowNativeError(SP_ERROR_PARAM, "AOT: mode %d is not an AOT_Mode", mode);
    }
    RequestAotMode(mode);
    return 0;
}

public any Native_AotIsBluHuman(Handle plugin, int numParams)
{
    return IsAotBluHuman(GetNativeCell(1));
}

public any Native_AotIsMissionBot(Handle plugin, int numParams)
{
    return IsAotMissionBot(GetNativeCell(1));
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
    return LoadAotMission(popfile);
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
