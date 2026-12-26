// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_DEV_INCLUDED
    #endinput
#endif
#define _AOT_DEV_INCLUDED

// AOT: admin commands for people who add maps and missions.
// Included from aot.sp.
//
//   sm_aot_maps                          every map file on the server and its missions
//   sm_aot_check [map]                   what AOT reads from a map's file, and what is wrong with it
//   sm_aot_spawn [name] [x y z [yaw]]    save a robot spawn point to this map's file
//
// The answers go to the console of whoever asked (the server console or
// rcon for the server itself). The mission commands (sm_aot_missions,
// sm_aot_mission, sm_mission) are in mission_vote.inc.

// Console lines sent to a player at a time: a long list at once overflows
// the client's reliable buffer and drops the client.
#define AOT_PRINT_CHUNK 20
#define AOT_PRINT_PACE 0.1

void InitAotDevCommands()
{
    RegAdminCmd("sm_aot_maps", Command_AotMaps, ADMFLAG_GENERIC, "List the AOT map files on this server and their missions");
    RegAdminCmd("sm_aot_check", Command_AotCheck, ADMFLAG_GENERIC, "sm_aot_check [map]: what AOT reads from a map's file, and what is wrong with it");
    RegAdminCmd("sm_aot_spawn", Command_AotSpawn, ADMFLAG_CONFIG, "sm_aot_spawn [name] [x y z [yaw]]: save a robot spawn point (where you stand) to this map's file");
    // Started here, as aot.sp starts the commands: the mission commands, the
    // vote and TF2's gate robots.
    InitAotMissionCommands();
}

void AotDevPrint(int client, const char[] format, any ...)
{
    char text[512];
    VFormat(text, sizeof(text), format, 3);
    if (client == 0)
    {
        PrintToServer("[AOT] %s", text);
    }
    else
    {
        PrintToConsole(client, "[AOT] %s", text);
    }
}

// A player who asked in chat is told where the answer went.
Action AotDevDone(int client)
{
    if (client != 0 && GetCmdReplySource() == SM_REPLY_TO_CHAT)
    {
        PrintToChat(client, "[AOT] The answer is in your console.");
    }
    return Plugin_Handled;
}

// Prints lines to a console a few at a time, then deletes them.
void PrintAotLines(int client, ArrayList lines)
{
    if (client == 0)
    {
        char line[256];
        for (int index = 0; index < lines.Length; index++)
        {
            lines.GetString(index, line, sizeof(line));
            PrintToServer("[AOT] %s", line);
        }
        delete lines;
        return;
    }
    DataPack pack;
    // Not stopped by a map change, which would leave the lines undeleted.
    CreateDataTimer(AOT_PRINT_PACE, Timer_AotPrintLines, pack, TIMER_REPEAT);
    pack.WriteCell(GetClientUserId(client));
    pack.WriteCell(lines);
    pack.WriteCell(0);
}

public Action Timer_AotPrintLines(Handle timer, DataPack pack)
{
    pack.Reset();
    int client = GetClientOfUserId(pack.ReadCell());
    ArrayList lines = view_as<ArrayList>(pack.ReadCell());
    DataPackPos at = pack.Position;
    int next = pack.ReadCell();
    char line[256];
    int end = next + AOT_PRINT_CHUNK;
    for (; client != 0 && next < lines.Length && next < end; next++)
    {
        lines.GetString(next, line, sizeof(line));
        PrintToConsole(client, "[AOT] %s", line);
    }
    if (client == 0 || next >= lines.Length)
    {
        delete lines;
        return Plugin_Stop;
    }
    pack.Position = at;
    pack.WriteCell(next);
    return Plugin_Continue;
}

// ---- sm_aot_maps -------------------------------------------------------------------

// aot_default_mission in words: "a random mission" or "the default mission X".
void DescribeAotDefaultMission(const char[] mission, char[] words, int size)
{
    if (StrEqual(mission, AOT_RANDOM_MISSION, false))
    {
        strcopy(words, size, "a random mission");
        return;
    }
    Format(words, size, "the default mission %s", mission);
}

public Action Command_AotMaps(int client, int args)
{
    char folder[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, folder, sizeof(folder), AOT_MAP_FILE_DIR);
    ArrayList maps = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
    DirectoryListing listing = OpenDirectory(folder);
    char name[PLATFORM_MAX_PATH];
    FileType type;
    while (listing != null && listing.GetNext(name, sizeof(name), type))
    {
        int length = strlen(name);
        if (type == FileType_File && length > 4 && StrEqual(name[length - 4], ".ini", false))
        {
            name[length - 4] = '\0';
            maps.PushString(name);
        }
    }
    delete listing;
    maps.Sort(Sort_Ascending, Sort_String);

    int withMission;
    char mission[AOT_MAX_MISSION];
    char words[AOT_MAX_MISSION + 32];
    ArrayList missions = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    for (int index = 0; index < maps.Length; index++)
    {
        maps.GetString(index, name, sizeof(name));
        missions.Clear();
        if (GetAotMapMissions(name, missions) == 0)
        {
            if (GetAotDefaultMission(name, mission, sizeof(mission)))
            {
                DescribeAotDefaultMission(mission, words, sizeof(words));
                AotDevPrint(client, "%s: no mission of its own (runs %s)", name, words);
            }
            else
            {
                AotDevPrint(client, "%s: no mission (stays a normal map)", name);
            }
            continue;
        }
        withMission++;
        missions.GetString(0, mission, sizeof(mission));
        if (missions.Length == 1)
        {
            AotDevPrint(client, "%s: %s", name, mission);
        }
        else
        {
            AotDevPrint(client, "%s: %s, and %d more to switch to", name, mission, missions.Length - 1);
        }
    }
    AotDevPrint(client, "%d map files in %s, %d listing a mission", maps.Length, AOT_MAP_FILE_DIR, withMission);
    if (GetAotDefaultMission("", mission, sizeof(mission)))
    {
        DescribeAotDefaultMission(mission, words, sizeof(words));
        AotDevPrint(client, "Every other normal map runs %s (aot_default_mission)", words);
    }
    delete missions;
    delete maps;
    return AotDevDone(client);
}

// ---- sm_aot_spawn ------------------------------------------------------------------

// Adds a line to the [spawns] section of a map's file, after the section's
// last line. The file and the section are made when they are missing; every
// other line of the file stays as it was.
bool SaveAotSpawnLine(const char[] mapName, const char[] entry)
{
    char path[PLATFORM_MAX_PATH];
    GetAotMapFilePath(mapName, path, sizeof(path));
    if (path[0] == '\0')
    {
        return false;
    }
    // The file as it was read, piece by piece: a piece is a line with its
    // line end, or part of a line too long for the buffer.
    ArrayList pieces = new ArrayList(ByteCountToCells(512));
    char piece[512];
    char trimmed[512];
    char section[AOT_INI_SECTION];
    int insertAt = -1;
    bool inSpawns;
    // The line being read belongs to [spawns]: the new line goes after it.
    bool counts;
    bool lineStart = true;
    File file = OpenFile(path, "r");
    if (file != null)
    {
        while (!file.EndOfFile() && file.ReadLine(piece, sizeof(piece)))
        {
            pieces.PushString(piece);
            int length = strlen(piece);
            bool lineEnd = length > 0 && piece[length - 1] == '\n';
            if (lineStart)
            {
                // Sections are told apart the way ReadAotIni does it.
                strcopy(trimmed, sizeof(trimmed), piece);
                int start = PrepareAotIniLine(trimmed, pieces.Length == 1);
                if (start != -1 && ReadAotIniSection(trimmed[start], section, sizeof(section)))
                {
                    inSpawns = StrEqual(section, AOT_MAP_SECTION_SPAWNS);
                }
                TrimString(piece);
                counts = inSpawns && piece[0] != '\0';
            }
            if (counts && lineEnd)
            {
                insertAt = pieces.Length;
            }
            lineStart = lineEnd;
        }
        delete file;
    }
    else
    {
        char folder[PLATFORM_MAX_PATH];
        BuildPath(Path_SM, folder, sizeof(folder), AOT_MAP_FILE_DIR);
        if (!DirExists(folder))
        {
            CreateDirectory(folder, 511);
        }
        FormatEx(piece, sizeof(piece), "; Attack on Teufort: %s\n", mapName);
        pieces.PushString(piece);
    }
    if (!lineStart)
    {
        // The file's last line had no line end.
        pieces.PushString("\n");
        if (counts)
        {
            insertAt = pieces.Length;
        }
    }
    FormatEx(piece, sizeof(piece), "%s\n", entry);
    if (insertAt == -1)
    {
        pieces.PushString("\n[spawns]\n");
        pieces.PushString(piece);
    }
    else if (insertAt >= pieces.Length)
    {
        pieces.PushString(piece);
    }
    else
    {
        pieces.ShiftUp(insertAt);
        pieces.SetString(insertAt, piece);
    }
    // Written next to the file first, so a failed write leaves the file as it was.
    char temporary[PLATFORM_MAX_PATH];
    FormatEx(temporary, sizeof(temporary), "%s.tmp", path);
    file = OpenFile(temporary, "w");
    bool saved = file != null;
    for (int index = 0; saved && index < pieces.Length; index++)
    {
        pieces.GetString(index, piece, sizeof(piece));
        saved = file.WriteString(piece, false);
    }
    delete file;
    delete pieces;
    // Windows renames only onto a name that is free.
    saved = saved && (!FileExists(path) || DeleteFile(path)) && RenameFile(path, temporary);
    if (!saved)
    {
        DeleteFile(temporary);
    }
    return saved;
}

// A number given to sm_aot_spawn: false for anything IsAotNumber refuses.
bool GetAotSpawnArg(int argument, float &number)
{
    char text[AOT_SPAWN_NUMBER];
    GetCmdArg(argument, text, sizeof(text));
    if (!IsAotNumber(text))
    {
        return false;
    }
    number = StringToFloat(text);
    return true;
}

public Action Command_AotSpawn(int client, int args)
{
    char name[64] = "spawnbot";
    if (args >= 1)
    {
        GetCmdArg(1, name, sizeof(name));
    }
    float origin[3];
    float yaw;
    if (args >= 4)
    {
        bool numbers = true;
        for (int axis = 0; axis < 3; axis++)
        {
            numbers = numbers && GetAotSpawnArg(2 + axis, origin[axis]);
        }
        numbers = numbers && (args < 5 || GetAotSpawnArg(5, yaw));
        if (!numbers)
        {
            AotDevPrint(client, "x, y, z and yaw must be plain numbers, such as -1227.54");
            return AotDevDone(client);
        }
    }
    else if (args <= 1 && client != 0 && IsClientInGame(client))
    {
        float angles[3];
        GetClientAbsOrigin(client, origin);
        GetClientAbsAngles(client, angles);
        yaw = angles[1];
    }
    else
    {
        AotDevPrint(client, "Usage: sm_aot_spawn [name] [x y z [yaw]]. Without x y z it takes where you stand; the name is spawnbot unless you give one");
        return AotDevDone(client);
    }
    if (!IsAotFileSafeName(name))
    {
        AotDevPrint(client, "Spawn name \"%s\" may only have letters, digits, _, - and .", name);
        return AotDevDone(client);
    }
    char entry[192];
    FormatEx(entry, sizeof(entry), "%s = %.2f %.2f %.2f %.0f", name, origin[0], origin[1], origin[2], yaw);
    if (SaveAotSpawnLine(g_AotMap, entry))
    {
        AotDevPrint(client, "Saved \"%s\" to %s/%s.ini. It is used from the next time the map loads", entry, AOT_MAP_FILE_DIR, g_AotMap);
    }
    else
    {
        AotDevPrint(client, "Could not write %s/%s.ini", AOT_MAP_FILE_DIR, g_AotMap);
    }
    return AotDevDone(client);
}
