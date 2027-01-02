// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_SPAWN_CATALOG_INCLUDED
    #endinput
#endif
#define _AOT_SPAWN_CATALOG_INCLUDED

// AOT: every robot spawn name a mission on this server can send robots to.
// Included from aot.sp.
//
// A map can switch to another mission after it loaded: a playlist plugin's
// answer comes over the network after the load (AOT_LoadMission), or an owner
// changes aot_popfile. Spawn points made after the load are deleted by TF2 on
// every round restart, which is every lost wave; TF2 then reads the mission
// again, rejects all of it ("Invalid Where argument") and no robot comes. That
// was AOT's old "Random map load fails" bug (titan.tf #73, 2021), when a
// Stripper filter named the spawns. So the names of every mission file on the
// server come with the map (spawns.inc), read here from scripts/population,
// and those of TF2's own missions in the mission catalogue
// (mission_catalog.inc), which use the MvM maps' names (spawnbot_main0,
// spawnbot_upper1...): one of them needs up to ten names, more than the
// map's spare points.

#define AOT_POPULATION_DIR "scripts/population"
// Names beyond this many get no points at load, so a server with hundreds of
// mission files cannot fill the map's entity slots with spawn points.
#define AOT_MAX_CATALOG_NAMES 32

// Spawn names the AOT templates use besides "spawnbot", also when their files
// are only inside the game's own packages.
char g_AotCommonSpawnNames[][] = {
    "spawnbot_giant",
    "spawnbot_chief",
    "spawnbot_mission_spy",
    "spawnbot_mission_sniper",
    "spawnbot_mission_engineer",
    "spawnbot_mission_sentry_buster",
    "spawnbot_mission_sentrybuster",
    "flankers",
    "behind"
};

StringMap g_AotSpawnCatalog;
int g_AotSpawnCatalogFiles = -1;
int g_AotSpawnCatalogBytes = -1;
int g_AotSpawnCatalogTime = -2;

// A mission file AOT can run on a normal map. The missions of the MvM maps
// (mvm_*) send robots to that map's own spawn rooms and run there; robot_*
// files are templates without spawn points.
bool IsAotCatalogPopfile(const char[] file)
{
    int length = strlen(file);
    return length > 4 && StrEqual(file[length - 4], ".pop", false)
        && strncmp(file, "mvm_", 4, false) != 0 && strncmp(file, "robot_", 6, false) != 0;
}

// The mission files in scripts/population (game folder and custom folders),
// with their number and total size.
void ListAotCatalogPopfiles(ArrayList files, int &count, int &bytes)
{
    count = 0;
    bytes = 0;
    DirectoryListing listing = OpenDirectory(AOT_POPULATION_DIR, true);
    if (listing == null)
    {
        return;
    }
    char file[PLATFORM_MAX_PATH];
    char path[PLATFORM_MAX_PATH];
    FileType type;
    while (listing.GetNext(file, sizeof(file), type))
    {
        if (type != FileType_File || !IsAotCatalogPopfile(file))
        {
            continue;
        }
        FormatEx(path, sizeof(path), "%s/%s", AOT_POPULATION_DIR, file);
        count++;
        bytes += FileSize(path, true);
        files.PushString(file);
    }
    delete listing;
}

// The spawn names of every mission file on the server. The files are read
// again only when their number or total size changed since the last map.
StringMap GetAotSpawnCatalog()
{
    ArrayList files = new ArrayList(ByteCountToCells(PLATFORM_MAX_PATH));
    int count;
    int bytes;
    ListAotCatalogPopfiles(files, count, bytes);
    int catalogTime = GetAotCatalogTime();
    if (g_AotSpawnCatalog == null || count != g_AotSpawnCatalogFiles || bytes != g_AotSpawnCatalogBytes || catalogTime != g_AotSpawnCatalogTime)
    {
        float started = GetEngineTime();
        delete g_AotSpawnCatalog;
        g_AotSpawnCatalog = new StringMap();
        for (int index = 0; index < sizeof(g_AotCommonSpawnNames); index++)
        {
            g_AotSpawnCatalog.SetValue(g_AotCommonSpawnNames[index], 1);
        }
        char file[PLATFORM_MAX_PATH];
        for (int index = 0; index < files.Length; index++)
        {
            files.GetString(index, file, sizeof(file));
            // Each #base file on disk is in the listing itself.
            AOT_CollectSpawnNames(file, g_AotSpawnCatalog, 0, false);
        }
        int stockMissions = CollectAotStockSpawnNames(g_AotSpawnCatalog);
        g_AotSpawnCatalogFiles = count;
        g_AotSpawnCatalogBytes = bytes;
        g_AotSpawnCatalogTime = catalogTime;
        LogMessage("AOT: read the robot spawn names of %d mission files and %d TF2 missions: %d names (%.0f ms)", count, stockMissions, g_AotSpawnCatalog.Size, (GetEngineTime() - started) * 1000.0);
    }
    delete files;
    return g_AotSpawnCatalog;
}
