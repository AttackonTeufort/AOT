// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MISSION_CATALOG_INCLUDED
    #endinput
#endif
#define _AOT_MISSION_CATALOG_INCLUDED

// AOT: the mission catalogue, every mission the server can run on a normal
// map (configs/aot/missions.cfg), and the missions one map can run.
// Included from aot.sp, before missions.inc, which uses its defines.
//
// The catalogue is made from the mission files with the release, one entry
// per mission:
//
//     "missions"
//     {
//         "int_big_apple_barricade"
//         {
//             "label"   "Big Apple Barricade"
//             "tier"    "int"        // norm, int, adv, exp, 666 or ""
//             "source"  "aot"        // aot: AOT's own; tf2: one of TF2's MvM missions
//             "waves"   "7"
//             "robots"  "250"
//             "tanks"   "2"
//             "map"     ""           // "": every map; else the one map it was made for
//         }
//     }
//
// The key is the mission name AOT_LoadMission takes. The entries come sorted
// by tier, then label, and AOT keeps that order. A map can run the missions
// of its own map file ([missions]), then every catalogue mission made for all
// maps or for this one, each once.

#define AOT_MISSION_CATALOG "configs/aot/missions.cfg"
// The reserved aot_default_mission value: a random catalogue mission.
#define AOT_RANDOM_MISSION "random"
// Missions the random pick tries before it gives up.
#define AOT_RANDOM_TRIES 8

enum struct AotCatalogEntry
{
    char name[AOT_MAX_MISSION];
    char label[64];
    char tier[8];
    char source[8];
    int waves;
    int robots;
    int tanks;
    char map[64];
    // Listed by the map's own file (only in a map's list, not the catalogue).
    bool listed;
}

ArrayList g_AotCatalog;
// Lower-case mission name -> index in g_AotCatalog.
StringMap g_AotCatalogIndex;
int g_AotCatalogTime = -1;
char g_AotCatalogCheckedMap[PLATFORM_MAX_PATH] = "-";

// The tiers in menu order; any other tier comes last, as "Other".
char g_AotTiers[][] = { "norm", "int", "adv", "exp", "666" };
char g_AotTierNames[][] = { "Normal", "Intermediate", "Advanced", "Expert", "666", "Other" };

int GetAotTierRank(const char[] tier)
{
    for (int rank = 0; rank < sizeof(g_AotTiers); rank++)
    {
        if (StrEqual(tier, g_AotTiers[rank], false))
        {
            return rank;
        }
    }
    return sizeof(g_AotTiers);
}

void GetAotTierName(int rank, char[] name, int maxlen)
{
    strcopy(name, maxlen, g_AotTierNames[rank < 0 || rank > sizeof(g_AotTiers) ? sizeof(g_AotTiers) : rank]);
}

// The catalogue, read again once per map when the file changed (an owner can
// add a mission without restarting the server).
void EnsureAotMissionCatalog()
{
    if (g_AotCatalog != null && StrEqual(g_AotCatalogCheckedMap, g_AotMap))
    {
        return;
    }
    strcopy(g_AotCatalogCheckedMap, sizeof(g_AotCatalogCheckedMap), g_AotMap);
    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), AOT_MISSION_CATALOG);
    int time = FileExists(path) ? GetFileTime(path, FileTime_LastChange) : -1;
    if (g_AotCatalog != null && time == g_AotCatalogTime)
    {
        return;
    }
    g_AotCatalogTime = time;
    delete g_AotCatalog;
    delete g_AotCatalogIndex;
    g_AotCatalog = new ArrayList(sizeof(AotCatalogEntry));
    g_AotCatalogIndex = new StringMap();
    if (time != -1)
    {
        ReadAotMissionCatalog(path);
    }
    LogMessage("AOT: the mission catalogue %s lists %d missions", AOT_MISSION_CATALOG, g_AotCatalog.Length);
}

void ReadAotMissionCatalog(const char[] path)
{
    KeyValues kv = new KeyValues("missions");
    if (!kv.ImportFromFile(path))
    {
        LogError("AOT: %s is not a valid KeyValues file; no mission catalogue", path);
        delete kv;
        return;
    }
    AotCatalogEntry entry;
    char key[AOT_MAX_MISSION];
    if (kv.GotoFirstSubKey())
    {
        do
        {
            kv.GetSectionName(entry.name, sizeof(entry.name));
            strcopy(key, sizeof(key), entry.name);
            LowerAotString(key);
            // A name tf_mvm_popfile would refuse, or a second entry for it.
            if (!IsAotMapMission(entry.name) || StrEqual(key, AOT_RANDOM_MISSION) || g_AotCatalogIndex.ContainsKey(key))
            {
                continue;
            }
            kv.GetString("label", entry.label, sizeof(entry.label), entry.name);
            kv.GetString("tier", entry.tier, sizeof(entry.tier));
            kv.GetString("source", entry.source, sizeof(entry.source), "aot");
            entry.waves = kv.GetNum("waves");
            entry.robots = kv.GetNum("robots");
            entry.tanks = kv.GetNum("tanks");
            kv.GetString("map", entry.map, sizeof(entry.map));
            LowerAotString(entry.tier);
            LowerAotString(entry.source);
            LowerAotString(entry.map);
            entry.listed = false;
            g_AotCatalogIndex.SetValue(key, g_AotCatalog.PushArray(entry));
        }
        while (kv.GotoNextKey());
    }
    delete kv;
}

int GetAotCatalogCount()
{
    EnsureAotMissionCatalog();
    return g_AotCatalog.Length;
}

bool GetAotCatalogEntry(int index, AotCatalogEntry entry)
{
    EnsureAotMissionCatalog();
    if (index < 0 || index >= g_AotCatalog.Length)
    {
        return false;
    }
    g_AotCatalog.GetArray(index, entry);
    return true;
}

int FindAotCatalogMission(const char[] mission)
{
    EnsureAotMissionCatalog();
    char key[AOT_MAX_MISSION];
    strcopy(key, sizeof(key), mission);
    LowerAotString(key);
    int index;
    return g_AotCatalogIndex.GetValue(key, index) ? index : -1;
}

// The shared template a map's own mission name points at: "<map>_<template>"
// without the map, else the name itself.
void GetAotMissionTemplate(const char[] mapName, const char[] mission, char[] templateName, int maxlen)
{
    int length = strlen(mapName);
    if (length > 0 && strncmp(mission, mapName, length, false) == 0 && mission[length] == '_')
    {
        strcopy(templateName, maxlen, mission[length + 1]);
    }
    else
    {
        strcopy(templateName, maxlen, mission);
    }
}

// What the menus show for a mission of a map's file: its catalogue entry or
// that of its template, else its name, with the tier its name starts with.
void DescribeAotListedMission(const char[] mapName, const char[] mission, AotCatalogEntry entry)
{
    char templateName[AOT_MAX_MISSION];
    GetAotMissionTemplate(mapName, mission, templateName, sizeof(templateName));
    int index = FindAotCatalogMission(mission);
    if (index == -1)
    {
        index = FindAotCatalogMission(templateName);
    }
    if (index == -1)
    {
        strcopy(entry.label, sizeof(entry.label), mission);
        entry.tier[0] = '\0';
        int split = FindCharInString(templateName, '_');
        if (split > 0 && split < sizeof(entry.tier))
        {
            strcopy(entry.tier, split + 1, templateName);
            if (GetAotTierRank(entry.tier) == sizeof(g_AotTiers))
            {
                entry.tier[0] = '\0';
            }
        }
        strcopy(entry.source, sizeof(entry.source), "aot");
        entry.waves = 0;
        entry.robots = 0;
        entry.tanks = 0;
        strcopy(entry.map, sizeof(entry.map), mapName);
    }
    else
    {
        g_AotCatalog.GetArray(index, entry);
    }
    strcopy(entry.name, sizeof(entry.name), mission);
    entry.listed = true;
}

bool IsAotCatalogEntryOnMap(AotCatalogEntry entry, const char[] mapName)
{
    return entry.map[0] == '\0' || StrEqual(entry.map, mapName, false);
}

// The missions a map can run: those of its own file first, then the
// catalogue's, each once. A mission of the file that only names a catalogue
// template ("<map>_<template>") stands for that template. Returns how many.
int GetAotAvailableMissions(const char[] mapName, ArrayList entries)
{
    EnsureAotMissionCatalog();
    StringMap seen = new StringMap();
    ArrayList listed = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    GetAotMapMissions(mapName, listed);
    AotCatalogEntry entry;
    char key[AOT_MAX_MISSION];
    for (int index = 0; index < listed.Length; index++)
    {
        listed.GetString(index, key, sizeof(key));
        DescribeAotListedMission(mapName, key, entry);
        entries.PushArray(entry);
        LowerAotString(key);
        seen.SetValue(key, 1);
        GetAotMissionTemplate(mapName, entry.name, key, sizeof(key));
        LowerAotString(key);
        seen.SetValue(key, 1);
    }
    delete listed;
    for (int index = 0; index < g_AotCatalog.Length; index++)
    {
        g_AotCatalog.GetArray(index, entry);
        strcopy(key, sizeof(key), entry.name);
        LowerAotString(key);
        if (IsAotCatalogEntryOnMap(entry, mapName) && !seen.ContainsKey(key))
        {
            seen.SetValue(key, 1);
            entries.PushArray(entry);
        }
    }
    delete seen;
    return entries.Length;
}

// Whether a map can run a mission: one its file lists, a catalogue mission
// for every map or for this one, or "<map>_<template>" of such a template.
// Never on mvm_ maps or maps nobody plays a match on.
bool IsAotMissionOnMap(const char[] mission, const char[] mapName)
{
    if (!IsAotMapMission(mission) || IsAotMvmMapName(mapName) || IsAotUnplayableMapName(mapName))
    {
        return false;
    }
    ArrayList listed = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    GetAotMapMissions(mapName, listed);
    bool found = false;
    char name[AOT_MAX_MISSION];
    for (int index = 0; index < listed.Length && !found; index++)
    {
        listed.GetString(index, name, sizeof(name));
        found = StrEqual(name, mission, false);
    }
    delete listed;
    if (found)
    {
        return true;
    }
    AotCatalogEntry entry;
    if (GetAotCatalogEntry(FindAotCatalogMission(mission), entry))
    {
        return IsAotCatalogEntryOnMap(entry, mapName);
    }
    GetAotMissionTemplate(mapName, mission, name, sizeof(name));
    return !StrEqual(name, mission) && GetAotCatalogEntry(FindAotCatalogMission(name), entry) && entry.map[0] == '\0';
}

// The mission each map ran last on this server (lower-case map -> mission),
// at its load or a later switch, so the next random pick can skip it.
StringMap g_AotLastMissions;

void RememberAotLastMission(const char[] mapName, const char[] mission)
{
    if (g_AotLastMissions == null)
    {
        g_AotLastMissions = new StringMap();
    }
    char key[PLATFORM_MAX_PATH];
    strcopy(key, sizeof(key), mapName);
    LowerAotString(key);
    g_AotLastMissions.SetString(key, mission);
}

bool GetAotLastMission(const char[] mapName, char[] mission, int maxlen)
{
    mission[0] = '\0';
    if (g_AotLastMissions == null)
    {
        return false;
    }
    char key[PLATFORM_MAX_PATH];
    strcopy(key, sizeof(key), mapName);
    LowerAotString(key);
    return g_AotLastMissions.GetString(key, mission, maxlen);
}

// aot_default_mission "random": a mission this map can run, picked anew each
// time it loads. It is one its map file lists, or a catalogue mission for all
// maps or for this one of a normal, intermediate or advanced tier, and its
// files are complete. The mission the map ran last is picked only when no
// other is complete. False when there is none; mission then stays as it was.
bool PickAotRandomMission(const char[] mapName, char[] mission, int maxlen)
{
    ArrayList entries = new ArrayList(sizeof(AotCatalogEntry));
    GetAotAvailableMissions(mapName, entries);
    char last[AOT_MAX_MISSION];
    GetAotLastMission(mapName, last, sizeof(last));
    ArrayList picks = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    bool lastOffered = false;
    AotCatalogEntry entry;
    for (int index = 0; index < entries.Length; index++)
    {
        entries.GetArray(index, entry);
        if (!entry.listed && GetAotTierRank(entry.tier) > 2)
        {
            continue;
        }
        if (last[0] != '\0' && StrEqual(entry.name, last, false))
        {
            lastOffered = true;
            continue;
        }
        picks.PushString(entry.name);
    }
    delete entries;
    int offered = picks.Length + (lastOffered ? 1 : 0);
    char name[AOT_MAX_MISSION];
    char loadName[AOT_MAX_MISSION];
    bool found = false;
    while (picks.Length > 0 && !found)
    {
        int pick = GetURandomInt() % picks.Length;
        picks.GetString(pick, name, sizeof(name));
        picks.Erase(pick);
        AOT_GetPopfileLoadName(mapName, name, loadName, sizeof(loadName));
        found = AOT_ArePopfileBasesPresent(loadName);
    }
    delete picks;
    if (!found && lastOffered)
    {
        strcopy(name, sizeof(name), last);
        AOT_GetPopfileLoadName(mapName, name, loadName, sizeof(loadName));
        found = AOT_ArePopfileBasesPresent(loadName);
    }
    if (found)
    {
        strcopy(mission, maxlen, name);
        LogMessage("AOT: %s picks the random mission %s, of %d it can run (last time: %s)", mapName, name, offered, last[0] != '\0' ? last : "none");
    }
    return found;
}

// The catalogue missions that are TF2's own (source "tf2"): they send robots
// to the MvM maps' spawn names (spawnbot_main0, spawnbot_upper1...), which
// spawn_catalog.inc adds to every map. Returns how many.
int CollectAotStockSpawnNames(StringMap names)
{
    EnsureAotMissionCatalog();
    int count;
    AotCatalogEntry entry;
    for (int index = 0; index < g_AotCatalog.Length; index++)
    {
        g_AotCatalog.GetArray(index, entry);
        if (StrEqual(entry.source, "tf2"))
        {
            // With its #base files: those are TF2's too, not in the listing.
            AOT_CollectSpawnNames(entry.name, names);
            count++;
        }
    }
    return count;
}

// When the catalogue file last changed, -1 without one: spawn_catalog.inc
// reads the names again when it changed.
int GetAotCatalogTime()
{
    EnsureAotMissionCatalog();
    return g_AotCatalogTime;
}

// ---- lists for the menus (mission_vote.inc) ---------------------------------------

// Where a mission is in a list of AotCatalogEntry, or -1.
int FindAotEntry(ArrayList entries, const char[] mission)
{
    AotCatalogEntry entry;
    for (int index = 0; index < entries.Length; index++)
    {
        entries.GetArray(index, entry);
        if (StrEqual(entry.name, mission, false))
        {
            return index;
        }
    }
    return -1;
}

// The missions this map can run, and the running one wherever it came from
// (aot_popfile or another plugin). The caller deletes the list.
ArrayList GetAotMenuMissions()
{
    ArrayList entries = new ArrayList(sizeof(AotCatalogEntry));
    GetAotAvailableMissions(g_AotMap, entries);
    if (g_AotPlanned && g_AotPopfile[0] != '\0' && FindAotEntry(entries, g_AotPopfile) == -1)
    {
        AotCatalogEntry entry;
        DescribeAotListedMission(g_AotMap, g_AotPopfile, entry);
        entry.listed = false;
        entries.PushArray(entry);
    }
    return entries;
}

bool IsAotRunningMission(const char[] mission)
{
    return g_AotPlanned && StrEqual(mission, g_AotPopfile, false);
}

// The label of a mission this map can run, else its name.
void GetAotMissionLabel(const char[] mission, char[] label, int maxlen)
{
    strcopy(label, maxlen, mission);
    ArrayList entries = GetAotMenuMissions();
    int index = FindAotEntry(entries, mission);
    if (index != -1)
    {
        AotCatalogEntry entry;
        entries.GetArray(index, entry);
        strcopy(label, maxlen, entry.label);
    }
    delete entries;
}
