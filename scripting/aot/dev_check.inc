// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_DEV_CHECK_INCLUDED
    #endinput
#endif
#define _AOT_DEV_CHECK_INCLUDED

// AOT: sm_aot_check [map], what AOT reads from a map's file, which mission
// the map runs and what is wrong with it. Registered in dev.inc.
// Included from aot.sp.

// Whether the map and its navigation mesh are on this server. A Workshop map
// is found under maps/workshop/<name>.ugc<id>, its mesh next to it. Without
// a mesh the robots cannot walk, so a missing one is a problem on a map that
// lists a mission. Returns how many problems it printed.
int CheckAotMapOnServer(int client, const char[] map, bool hasMission)
{
    char found[PLATFORM_MAX_PATH];
    if (StrEqual(map, g_AotMap))
    {
        GetCurrentMap(found, sizeof(found));
    }
    else
    {
        FindMapResult result = FindMap(map, found, sizeof(found));
        if (result == FindMap_PossiblyAvailable)
        {
            AotDevPrint(client, "  map: a Workshop map not downloaded yet, so its navigation mesh cannot be checked");
            return 0;
        }
        if (result == FindMap_NotFound || result == FindMap_FuzzyMatch)
        {
            AotDevPrint(client, "  problem: the map itself (maps/%s.bsp) is not on this server", map);
            return 1;
        }
    }
    char path[PLATFORM_MAX_PATH];
    FormatEx(path, sizeof(path), "maps/%s.nav", found);
    if (FileExists(path, true))
    {
        AotDevPrint(client, "  navigation mesh: %s", path);
        return 0;
    }
    if (!hasMission)
    {
        AotDevPrint(client, "  navigation mesh: %s not found. Robots will need one once the map has a mission (nav_generate makes it)", path);
        return 0;
    }
    if (g_CvarAotNavGenerate.BoolValue)
    {
        AotDevPrint(client, "  navigation mesh: %s not found yet. AOT makes it the next time the map runs on an empty server (aot_nav_generate 1)", path);
        return 0;
    }
    AotDevPrint(client, "  problem: navigation mesh %s not found. Robots cannot walk without one (nav_generate makes it)", path);
    return 1;
}

// sm_aot_check for a map with no map file: it runs aot_default_mission, or
// stays a normal map when that is off.
Action CheckAotMapWithoutFile(int client, const char[] map)
{
    char mission[AOT_MAX_MISSION];
    if (!GetAotDefaultMission(map, mission, sizeof(mission)))
    {
        AotDevPrint(client, "%s has no map file (%s/%s.ini) and aot_default_mission is off or skips it, so it stays a normal map", map, AOT_MAP_FILE_DIR, map);
        return AotDevDone(client);
    }
    char words[AOT_MAX_MISSION + 32];
    DescribeAotDefaultMission(mission, words, sizeof(words));
    AotDevPrint(client, "%s: no map file, runs %s (aot_default_mission)", map, words);
    char loadName[AOT_MAX_MISSION];
    AOT_GetPopfileLoadName(map, mission, loadName, sizeof(loadName));
    int problemCount = CheckAotMapOnServer(client, map, true);
    // random has no file of its own: each load picks a complete mission.
    if (!StrEqual(mission, AOT_RANDOM_MISSION, false) && !AOT_ArePopfileBasesPresent(loadName))
    {
        AotDevPrint(client, "  problem: the default mission's file scripts/population/%s.pop is missing or incomplete", loadName);
        problemCount++;
    }
    if (problemCount == 0)
    {
        AotDevPrint(client, "%s: ok", map);
    }
    else
    {
        AotDevPrint(client, "%s: %d problems", map, problemCount);
    }
    return AotDevDone(client);
}

public Action Command_AotCheck(int client, int args)
{
    char map[PLATFORM_MAX_PATH];
    strcopy(map, sizeof(map), g_AotMap);
    if (args >= 1)
    {
        char raw[PLATFORM_MAX_PATH];
        GetCmdArg(1, raw, sizeof(raw));
        NormalizeAotMapName(raw, map, sizeof(map));
    }
    ArrayList file = ReadAotMapFile(map);
    if (file == null)
    {
        return CheckAotMapWithoutFile(client, map);
    }
    int spawns;
    int removals;
    AotIniLine line;
    for (int index = 0; index < file.Length; index++)
    {
        file.GetArray(index, line);
        spawns += IsAotMapLine(line, AOT_MAP_SECTION_SPAWNS) ? 1 : 0;
        removals += IsAotMapLine(line, AOT_MAP_SECTION_REMOVE) ? 1 : 0;
    }
    delete file;

    char mission[AOT_MAX_MISSION];
    ArrayList missions = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    AotDevPrint(client, "%s: %s/%s.ini", map, AOT_MAP_FILE_DIR, map);
    int missionCount = GetAotMapMissions(map, missions);
    bool runsDefault = missionCount == 0 && GetAotDefaultMission(map, mission, sizeof(mission));
    if (runsDefault)
    {
        char words[AOT_MAX_MISSION + 32];
        DescribeAotDefaultMission(mission, words, sizeof(words));
        AotDevPrint(client, "  missions: none listed, runs %s (aot_default_mission)", words);
    }
    else if (missionCount == 0)
    {
        AotDevPrint(client, "  missions: none, so the map stays a normal map");
    }
    else
    {
        missions.GetString(0, mission, sizeof(mission));
        AotDevPrint(client, "  missions: %d, starts with %s", missionCount, IsAotMapMissionFixed(map) ? mission : "a random mission, one of these or of the catalogue");
    }
    delete missions;
    AotDevPrint(client, "  spawn points placed by hand: %d", spawns);
    AotDevPrint(client, "  removals: %d", removals);

    int problemCount = CheckAotMapOnServer(client, map, missionCount > 0 || runsDefault);
    ArrayList problems = new ArrayList(ByteCountToCells(256));
    FindAotMapFileProblems(map, problems);
    char text[256];
    for (int index = 0; index < problems.Length; index++)
    {
        problems.GetString(index, text, sizeof(text));
        AotDevPrint(client, "  problem: %s", text);
    }
    problemCount += problems.Length;
    delete problems;
    if (problemCount == 0)
    {
        AotDevPrint(client, "%s: ok", map);
    }
    else
    {
        AotDevPrint(client, "%s: %d problems", map, problemCount);
    }
    return AotDevDone(client);
}

