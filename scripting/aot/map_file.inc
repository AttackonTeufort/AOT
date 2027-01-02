// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MAP_FILE_INCLUDED
    #endinput
#endif
#define _AOT_MAP_FILE_INCLUDED

// AOT: a map's file, addons/sourcemod/configs/aot/maps/<map>.ini.
// Included from aot.sp.
//
// One file holds everything AOT is told about one map, so a map is added to
// a server (or shipped in a map pack) by dropping in one file:
//
//   [missions]                      ; the missions the map can run
//   mission = adv_wormhole_wreck
//   mission = int_stardust_crusade  ; more lines: missions the map can switch to
//   fixed = yes                     ; always start with the first one, never a random one
//
//   [spawns]                        ; hand-placed robot spawn points
//   spawnbot = -1227.54 2196.81 -350.97         ; <spawn name> = x y z
//   spawnbot_giant = -1100 2196 -350 90         ; or x y z yaw
//
//   [starts]                        ; where the robots start instead of in the team's base
//   blu = -2336 -64 112 0           ; robots on BLU's side: x y z or x y z yaw
//   red = 2336 -64 112 180          ; robots on RED's side (the humans attack as BLU)
//
//   [remove]                        ; entities taken off the map while it loads
//   name = door_lightblock          ; by targetname
//   class = func_respawnroomvisualizer          ; by class
//
// With aot_default_mission "random" (the default) a map starts with a random
// one of its missions or the catalogue's, unless its file says "fixed = yes";
// with a mission name there, it starts with the first one its file lists. A
// map with no file, or a file with no mission, runs aot_default_mission
// (missions.inc). A
// Workshop map's file is named after the map alone, without "workshop/" and
// the ".ugc<id>" ending.

#define AOT_MAP_FILE_DIR "configs/aot/maps"
#define AOT_MAP_SECTION_MISSIONS "missions"
#define AOT_MAP_SECTION_SPAWNS "spawns"
#define AOT_MAP_SECTION_STARTS "starts"
#define AOT_MAP_SECTION_REMOVE "remove"

// A name AOT puts in a path or a spawn point: letters, digits, "_", "-" and
// ".", and no "..".
bool IsAotFileSafeName(const char[] name)
{
    if (name[0] == '\0' || StrContains(name, "..") != -1)
    {
        return false;
    }
    for (int index = 0; name[index] != '\0'; index++)
    {
        char current = name[index];
        if (!IsCharAlpha(current) && !IsCharNumeric(current) && current != '_' && current != '-' && current != '.')
        {
            return false;
        }
    }
    return true;
}

// The full path of a map's file; "" for a name that cannot be a file name.
void GetAotMapFilePath(const char[] mapName, char[] path, int maxlen)
{
    path[0] = '\0';
    if (IsAotFileSafeName(mapName))
    {
        BuildPath(Path_SM, path, maxlen, "%s/%s.ini", AOT_MAP_FILE_DIR, mapName);
    }
}

// The lines of a map's file (AotIniLine), or null when the map has none.
// The caller deletes the list.
ArrayList ReadAotMapFile(const char[] mapName)
{
    char path[PLATFORM_MAX_PATH];
    GetAotMapFilePath(mapName, path, sizeof(path));
    return path[0] != '\0' ? ReadAotIni(path) : null;
}

// Whether a line is "key = ..." of a section.
bool IsAotMapLine(AotIniLine line, const char[] section, const char[] key = "")
{
    return !line.bad && StrEqual(line.section, section) && (key[0] == '\0' || StrEqual(line.key, key, false));
}

// A mission name AOT can load: safe for tf_mvm_popfile and short enough to keep.
bool IsAotMapMission(const char[] mission)
{
    return AOT_IsSafePopfile(mission) && strlen(mission) < AOT_MAX_MISSION;
}

// The missions a map's file lists, in the file's order and each once. The
// first is the mission the map starts with. Returns how many.
int GetAotMapMissions(const char[] mapName, ArrayList missions)
{
    ArrayList file = ReadAotMapFile(mapName);
    if (file == null)
    {
        return 0;
    }
    AotIniLine line;
    for (int index = 0; index < file.Length; index++)
    {
        file.GetArray(index, line);
        if (IsAotMapLine(line, AOT_MAP_SECTION_MISSIONS, "mission") && IsAotMapMission(line.value) && missions.FindString(line.value) == -1)
        {
            missions.PushString(line.value);
        }
    }
    delete file;
    return missions.Length;
}

// Whether a map's file says "fixed = yes" in [missions]: the map always
// starts with the first mission it lists, never a random one.
bool IsAotMapFileFixed(const char[] mapName)
{
    ArrayList file = ReadAotMapFile(mapName);
    if (file == null)
    {
        return false;
    }
    bool fixed = false;
    AotIniLine line;
    for (int index = 0; index < file.Length; index++)
    {
        file.GetArray(index, line);
        if (IsAotMapLine(line, AOT_MAP_SECTION_MISSIONS, "fixed"))
        {
            fixed = StrEqual(line.value, "yes", false);
        }
    }
    delete file;
    return fixed;
}

// The mission a map's file starts the map with when it is fixed.
bool GetAotMapStartMission(const char[] mapName, char[] mission, int maxlen)
{
    mission[0] = '\0';
    ArrayList missions = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    if (GetAotMapMissions(mapName, missions) > 0)
    {
        missions.GetString(0, mission, maxlen);
    }
    delete missions;
    return mission[0] != '\0';
}

// The longest number of a spawn point AOT reads, plus one.
#define AOT_SPAWN_NUMBER 24

// A plain decimal number: an optional sign, digits and at most one ".", as
// in -1227.54 or .5. Not 1e3, 0x10, inf or nan, which StringToFloat would
// take. tools/map-files.ts has the same rule.
bool IsAotNumber(const char[] text)
{
    int index = (text[0] == '+' || text[0] == '-') ? 1 : 0;
    int digits;
    bool point;
    for (; text[index] != '\0'; index++)
    {
        if (IsCharNumeric(text[index]))
        {
            digits++;
        }
        else if (text[index] == '.' && !point)
        {
            point = true;
        }
        else
        {
            return false;
        }
    }
    return digits > 0;
}

// "x y z" or "x y z yaw" as a spawn point's origin and angles. False when
// the value is something else: it would put a robot at 0 0 0.
bool ReadAotSpawnValue(const char[] value, char[] origin, int originLen, char[] angles, int anglesLen)
{
    char parts[4][AOT_SPAWN_NUMBER];
    int numbers;
    int index;
    while (value[index] != '\0')
    {
        if (value[index] == ' ' || value[index] == '\t')
        {
            index++;
            continue;
        }
        if (numbers >= 4)
        {
            return false;
        }
        int length;
        while (value[index] != '\0' && value[index] != ' ' && value[index] != '\t')
        {
            if (length >= AOT_SPAWN_NUMBER - 1)
            {
                return false;
            }
            parts[numbers][length++] = value[index++];
        }
        parts[numbers][length] = '\0';
        if (!IsAotNumber(parts[numbers++]))
        {
            return false;
        }
    }
    if (numbers < 3)
    {
        return false;
    }
    FormatEx(origin, originLen, "%s %s %s", parts[0], parts[1], parts[2]);
    FormatEx(angles, anglesLen, "0 %s 0", numbers == 4 ? parts[3] : "0");
    return true;
}

// The places a map's file gives the robots of a side to start from ([starts]),
// for a map whose base is a closed room they can't leave (pd_circus, where a
// player walks into a teleporter). They take the place of what the lists hold.
// Returns how many; none leaves the lists alone.
int ReadAotMapStarts(const char[] mapName, bool robotsRed, ArrayList origins, ArrayList angles)
{
    ArrayList file = ReadAotMapFile(mapName);
    int found;
    char origin[64];
    char angle[64];
    AotIniLine line;
    for (int index = 0; file != null && index < file.Length; index++)
    {
        file.GetArray(index, line);
        if (!IsAotMapLine(line, AOT_MAP_SECTION_STARTS, robotsRed ? "red" : "blu")
            || !ReadAotSpawnValue(line.value, origin, sizeof(origin), angle, sizeof(angle)))
        {
            continue;
        }
        if (found++ == 0)
        {
            origins.Clear();
            angles.Clear();
        }
        origins.PushString(origin);
        angles.PushString(angle);
    }
    delete file;
    return found;
}

// What is wrong with a map's file, one line of text each, for the error log
// when the map loads and for sm_aot_check. Returns how many problems.
int FindAotMapFileProblems(const char[] mapName, ArrayList problems)
{
    ArrayList file = ReadAotMapFile(mapName);
    if (file == null)
    {
        return 0;
    }
    char text[256];
    char origin[64];
    char angles[64];
    char loadName[AOT_MAX_MISSION];
    AotIniLine line;
    for (int index = 0; index < file.Length; index++)
    {
        file.GetArray(index, line);
        text[0] = '\0';
        if (line.tooLong)
        {
            FormatEx(text, sizeof(text), "line %d: too long: a line may have %d characters, a key %d and a value %d", line.number, AOT_INI_MAX_LINE, AOT_INI_KEY - 1, AOT_INI_VALUE - 1);
        }
        else if (line.bad)
        {
            FormatEx(text, sizeof(text), "line %d: \"%s\" is not \"key = value\"", line.number, line.value);
        }
        else if (StrEqual(line.section, AOT_MAP_SECTION_MISSIONS))
        {
            if (StrEqual(line.key, "fixed", false))
            {
                if (!StrEqual(line.value, "yes", false) && !StrEqual(line.value, "no", false))
                {
                    FormatEx(text, sizeof(text), "line %d: fixed is yes or no, not \"%s\"", line.number, line.value);
                }
            }
            else if (!StrEqual(line.key, "mission", false))
            {
                FormatEx(text, sizeof(text), "line %d: [missions] takes \"mission = <name>\" and \"fixed = yes\" lines, not \"%s\"", line.number, line.key);
            }
            else if (!AOT_IsSafePopfile(line.value))
            {
                FormatEx(text, sizeof(text), "line %d: mission \"%s\" may only have letters, digits, _ and -", line.number, line.value);
            }
            else if (!IsAotMapMission(line.value))
            {
                FormatEx(text, sizeof(text), "line %d: mission %s is longer than %d characters", line.number, line.value, AOT_MAX_MISSION - 1);
            }
            else
            {
                AOT_GetPopfileLoadName(mapName, line.value, loadName, sizeof(loadName));
                if (!AOT_ArePopfileBasesPresent(loadName))
                {
                    FormatEx(text, sizeof(text), "line %d: mission %s has no complete file (scripts/population/%s.pop and its #base files)", line.number, line.value, loadName);
                }
            }
        }
        else if (StrEqual(line.section, AOT_MAP_SECTION_SPAWNS))
        {
            if (!IsAotFileSafeName(line.key))
            {
                FormatEx(text, sizeof(text), "line %d: spawn name \"%s\" may only have letters, digits, _, - and .", line.number, line.key);
            }
            else if (!ReadAotSpawnValue(line.value, origin, sizeof(origin), angles, sizeof(angles)))
            {
                FormatEx(text, sizeof(text), "line %d: %s = \"%s\" is not \"x y z\" or \"x y z yaw\"", line.number, line.key, line.value);
            }
        }
        else if (StrEqual(line.section, AOT_MAP_SECTION_STARTS))
        {
            if (!StrEqual(line.key, "blu", false) && !StrEqual(line.key, "red", false))
            {
                FormatEx(text, sizeof(text), "line %d: [starts] takes \"blu = x y z\" and \"red = x y z\" lines, not \"%s\"", line.number, line.key);
            }
            else if (!ReadAotSpawnValue(line.value, origin, sizeof(origin), angles, sizeof(angles)))
            {
                FormatEx(text, sizeof(text), "line %d: %s = \"%s\" is not \"x y z\" or \"x y z yaw\"", line.number, line.key, line.value);
            }
        }
        else if (StrEqual(line.section, AOT_MAP_SECTION_REMOVE))
        {
            if (!StrEqual(line.key, "name", false) && !StrEqual(line.key, "class", false))
            {
                FormatEx(text, sizeof(text), "line %d: [remove] takes \"name = <targetname>\" and \"class = <classname>\" lines, not \"%s\"", line.number, line.key);
            }
            else if (line.value[0] == '\0')
            {
                FormatEx(text, sizeof(text), "line %d: %s has no value", line.number, line.key);
            }
        }
        else
        {
            FormatEx(text, sizeof(text), "line %d: [%s] is not a section AOT reads (missions, spawns, starts, remove)", line.number, line.section);
        }
        if (text[0] != '\0')
        {
            problems.PushString(text);
        }
    }
    delete file;
    return problems.Length;
}

// Says in the error log what is wrong with the file of a map that loads.
void LogAotMapFileProblems(const char[] mapName)
{
    ArrayList problems = new ArrayList(ByteCountToCells(256));
    FindAotMapFileProblems(mapName, problems);
    char text[256];
    for (int index = 0; index < problems.Length; index++)
    {
        problems.GetString(index, text, sizeof(text));
        LogError("AOT: %s/%s.ini %s", AOT_MAP_FILE_DIR, mapName, text);
    }
    delete problems;
}
