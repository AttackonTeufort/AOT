#if defined _AOT_DEV_INCLUDED
    #endinput
#endif
#define _AOT_DEV_INCLUDED

// AOT: admin commands for people who add maps and missions.
// Included from aot.sp.
//
//   sm_aot_maps                          every map file on the server and its missions
//   sm_aot_check [map]                   what AOT reads from a map's file, and what is wrong with it
//   sm_aot_missions                      the missions this map can run
//   sm_aot_mission <name>                switch this map to a mission now
//   sm_aot_spawn [name] [x y z [yaw]]    save a robot spawn point to this map's file
//
// The answers go to the console of whoever asked (the server console or
// rcon for the server itself).

void InitAotDevCommands()
{
    RegAdminCmd("sm_aot_maps", Command_AotMaps, ADMFLAG_GENERIC, "List the AOT map files on this server and their missions");
    RegAdminCmd("sm_aot_check", Command_AotCheck, ADMFLAG_GENERIC, "sm_aot_check [map]: what AOT reads from a map's file, and what is wrong with it");
    RegAdminCmd("sm_aot_missions", Command_AotMissions, ADMFLAG_GENERIC, "List the missions this map can run");
    RegAdminCmd("sm_aot_mission", Command_AotMission, ADMFLAG_CHANGEMAP, "sm_aot_mission <name>: switch this AOT map to a mission now");
    RegAdminCmd("sm_aot_spawn", Command_AotSpawn, ADMFLAG_CONFIG, "sm_aot_spawn [name] [x y z [yaw]]: save a robot spawn point (where you stand) to this map's file");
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

// ---- sm_aot_maps -------------------------------------------------------------------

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
    ArrayList missions = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    for (int index = 0; index < maps.Length; index++)
    {
        maps.GetString(index, name, sizeof(name));
        missions.Clear();
        if (GetAotMapMissions(name, missions) == 0)
        {
            if (GetAotDefaultMission(name, mission, sizeof(mission)))
            {
                AotDevPrint(client, "%s: no mission of its own (runs the default mission %s)", name, mission);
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
        AotDevPrint(client, "Every other normal map runs the default mission %s (aot_default_mission)", mission);
    }
    delete missions;
    delete maps;
    return AotDevDone(client);
}

// ---- sm_aot_missions, sm_aot_mission -----------------------------------------------

public Action Command_AotMissions(int client, int args)
{
    ArrayList missions = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    GetAotMapMissions(g_AotMap, missions);
    // The running mission can come from aot_popfile or another plugin.
    if (g_AotPlanned && g_AotPopfile[0] != '\0' && missions.FindString(g_AotPopfile) == -1)
    {
        missions.PushString(g_AotPopfile);
    }
    char mission[AOT_MAX_MISSION];
    char loadName[AOT_MAX_MISSION];
    for (int index = 0; index < missions.Length; index++)
    {
        missions.GetString(index, mission, sizeof(mission));
        AOT_GetPopfileLoadName(g_AotMap, mission, loadName, sizeof(loadName));
        bool running = g_AotRuntime && StrEqual(mission, g_AotPopfile, false);
        AotDevPrint(client, "%s (%s.pop)%s%s", mission, loadName, running ? ", running" : "", AOT_ArePopfileBasesPresent(loadName) ? "" : ", INCOMPLETE: see the error log");
    }
    if (missions.Length == 0)
    {
        AotDevPrint(client, "%s has no mission: add a [missions] section to %s/%s.ini", g_AotMap, AOT_MAP_FILE_DIR, g_AotMap);
    }
    else if (!g_AotPlanned)
    {
        AotDevPrint(client, "%s did not load as AOT: change to the map again after adding its first mission", g_AotMap);
    }
    delete missions;
    return AotDevDone(client);
}

public Action Command_AotMission(int client, int args)
{
    char mission[AOT_MAX_MISSION];
    GetCmdArg(1, mission, sizeof(mission));
    TrimString(mission);
    if (args < 1 || mission[0] == '\0')
    {
        AotDevPrint(client, "Usage: sm_aot_mission <name>. sm_aot_missions lists this map's missions");
    }
    else if (!g_AotPlanned)
    {
        AotDevPrint(client, "%s did not load as AOT, so it cannot switch missions", g_AotMap);
    }
    else if (LoadAotMission(mission))
    {
        AotDevPrint(client, "%s now runs mission %s", g_AotMap, mission);
    }
    else
    {
        AotDevPrint(client, "%s stays on mission %s: %s is not a safe name or its files are incomplete (see the error log)", g_AotMap, g_AotPopfile, mission);
    }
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
