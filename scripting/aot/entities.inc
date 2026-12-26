// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ENTITIES_INCLUDED
    #endinput
#endif
#define _AOT_ENTITIES_INCLUDED

// AOT: the hand-made map edits of a map's file (map_file.inc).
// Included from aot.sp.

// AOT's own map edits for AOT, made while the map loads, before its
// entities exist (OnMapInit). They used to come from the Stripper plugin,
// which edited every map on the server: its global filter renamed every BLU
// spawn point to "spawnbot", on normal maps too, and it ran in the same
// forward as AOT in no fixed order. Now only a map that loads as AOT is
// changed, and AOT makes all of its edits in one place:
//   - entities the map's file removes, by name or by class;
//   - the edits of other plugins (AOT_OnMapEdit);
//   - the hand-placed robot spawns of the map's file;
//   - BLU's own spawn rooms as robot spawns (AppendAotSpawns).

// An old install can still have Stripper.smx. It would rename every BLU
// spawn point on every map again, so say so in the error log.
void WarnAotStripperLoaded()
{
    if (FindPluginByFile("Stripper.smx") != null)
    {
        LogError("AOT: Stripper.smx is still loaded. AOT makes the AOT map edits itself; remove addons/sourcemod/plugins/Stripper.smx and configs/stripper");
    }
}

// Removes the entities the map's file names in [remove]: "name = <targetname>"
// and "class = <classname>".
void RemoveAotMapEntities(const char[] mapName)
{
    ArrayList file = ReadAotMapFile(mapName);
    if (file == null)
    {
        return;
    }
    StringMap names = new StringMap();
    StringMap classes = new StringMap();
    AotIniLine line;
    for (int index = 0; index < file.Length; index++)
    {
        file.GetArray(index, line);
        if (line.value[0] == '\0')
        {
            continue;
        }
        if (IsAotMapLine(line, AOT_MAP_SECTION_REMOVE, "name"))
        {
            names.SetValue(line.value, 1);
        }
        else if (IsAotMapLine(line, AOT_MAP_SECTION_REMOVE, "class"))
        {
            LowerAotString(line.value);
            classes.SetValue(line.value, 1);
        }
    }
    delete file;

    if (names.Size > 0 || classes.Size > 0)
    {
        int removed;
        char targetname[128];
        char classname[128];
        int dummy;
        for (int index = EntityLump.Length() - 1; index >= 0; index--)
        {
            EntityLumpEntry entry = EntityLump.Get(index);
            GetAotLumpKey(entry, "targetname", targetname, sizeof(targetname));
            GetAotLumpKey(entry, "classname", classname, sizeof(classname));
            delete entry;
            LowerAotString(classname);
            if ((targetname[0] != '\0' && names.GetValue(targetname, dummy)) || classes.GetValue(classname, dummy))
            {
                EntityLump.Erase(index);
                removed++;
            }
        }
        LogMessage("AOT: %s loses %d entities named in its map file", mapName, removed);
    }
    delete names;
    delete classes;
}

// Adds the robot spawn points of the map's file ([spawns], "<spawn name> =
// x y z" or "x y z yaw"). The "spawnbot" points are also listed with the
// other robot spawns (origins, angles), and are left out when the map has
// robot spawns of its own (ownSpawnbot). A point with another name (for
// example spawnbot_giant) is placed for robots a mission sends to that name,
// unless the map has that name already (have). Returns how many "spawnbot"
// points it added.
int AppendAotMapSpawns(const char[] mapName, ArrayList origins, ArrayList angles, StringMap have, bool ownSpawnbot)
{
    ArrayList file = ReadAotMapFile(mapName);
    if (file == null)
    {
        return 0;
    }
    // Names the map itself has; the file's own points do not count.
    StringMap mapHas = have.Clone();
    int added;
    int named;
    int dummy;
    char origin[64];
    char angle[64];
    AotIniLine line;
    for (int index = 0; index < file.Length; index++)
    {
        file.GetArray(index, line);
        // A broken line is named in the error log (LogAotMapFileProblems).
        if (!IsAotMapLine(line, AOT_MAP_SECTION_SPAWNS) || !IsAotFileSafeName(line.key) || !ReadAotSpawnValue(line.value, origin, sizeof(origin), angle, sizeof(angle)))
        {
            continue;
        }
        if (StrEqual(line.key, "spawnbot"))
        {
            if (!ownSpawnbot)
            {
                AppendAotSpawnEntry("spawnbot", origin, angle, false);
                PushAotSpawn(origins, angles, origin, angle);
                added++;
            }
        }
        else if (!mapHas.GetValue(line.key, dummy))
        {
            AppendAotSpawnEntry(line.key, origin, angle, false);
            have.SetValue(line.key, 1);
            named++;
        }
    }
    delete file;
    delete mapHas;
    if (named > 0)
    {
        LogMessage("AOT: %s gets %d hand-placed spawn points with names of their own", mapName, named);
    }
    return added;
}

// TF2's game modes that run on VScript, by the folder of their script: Versus
// Saxton Hale (vsh_ maps) and Zombie Infection (zi_ maps). Their script takes
// the teams and the round over (it moves players between RED and BLU and ends
// the round itself), which leaves no Mann vs. Machine: the robots stood in
// their spawn and no wave could be won. AOT leaves such a script out of the
// map, so the map plays as a normal map with waves.
//
// Hell of a Mann (hell_of_a_mann/hell.nut, vsh_outburst) belongs to Versus
// Saxton Hale: it respawns VSH's players (VSH's GetValidMercs) and keeps one
// random spawn group, killing every spawn point whose name starts with
// "spawn". That took the robots' "spawnbot" points too, so the waves came with
// no robots ("Invalid Where argument 'spawnbot'"). It goes with its mode.
// Blood Money (freakscript.nut, cp_freaky_fair, on an info_target) has its own
// money and removes tf_mann_vs_machine_stats at each round start. TF2's
// population manager keeps using the removed stats, so the server stopped when
// a wave started.
// Lumberyard's Halloween event (graveyard.nut, arena_lumberyard_event) turns
// every player who dies after the setup into a ghost, robots too, and makes a
// game_round_win of its own as soon as nobody of a team is left. AOT removes
// only the map's own, so killing the first robots ended the round and lost
// the wave. The map's spells and pumpkins do not need the script.
static const char g_AotModeScripts[][] = {"vssaxtonhale/", "infection/", "hell_of_a_mann/", "freakscript", "graveyard"};
static const char g_AotModeScriptWhy[][] = {
    "it takes the teams and the round over",
    "it takes the teams and the round over",
    "it belongs to Versus Saxton Hale and removes the robots' spawn points",
    "it has its own money and removes the stats TF2 counts a wave's credits with",
    "it makes a ghost of every player who dies and ends the round when a team is dead"};

// A map can bring its own upgrades list for its own game mode (cp_freaky_fair
// gives its gamerules SetCustomUpgradesFile). A mission's robots and the
// credits are made for TF2's list.
void RemoveAotMapUpgrades(const char[] mapName, EntityLumpEntry entry)
{
    char key[64];
    char value[PLATFORM_MAX_PATH];
    for (int index = entry.Length - 1; index >= 0; index--)
    {
        entry.Get(index, key, sizeof(key), value, sizeof(value));
        if (StrContains(value, "SetCustomUpgradesFile", false) != -1)
        {
            entry.Erase(index);
            LogMessage("AOT: %s has its own upgrades list; AOT leaves it out, as a mission is made for TF2's", mapName);
        }
    }
}

//
// Mannpower (tf_logic_mannpower, ctf_hellfire, ctf_thundermountain) is the
// same: its power-ups and grappling hooks are no part of Mann vs. Machine, and
// TF2 keeps the mode (tf_powerup_mode) on for the next map, where the waves
// then came with no robots (cp_foundry after ctf_hellfire). AOT leaves the
// Mannpower logic out and turns the mode off on every AOT map.
void RemoveAotModeScripts(const char[] mapName)
{
    char classname[64];
    char script[PLATFORM_MAX_PATH];
    ConVar powerupMode = FindConVar("tf_powerup_mode");
    if (powerupMode != null && powerupMode.IntValue != 0)
    {
        powerupMode.IntValue = 0;
        LogMessage("AOT: %s: Mannpower mode was still on from the map before; AOT turns it off (tf_powerup_mode 0)", mapName);
    }
    for (int index = EntityLump.Length() - 1; index >= 0; index--)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        GetAotLumpKey(entry, "vscripts", script, sizeof(script));
        RemoveAotMapUpgrades(mapName, entry);
        delete entry;
        if (StrEqual(classname, "tf_logic_mannpower", false))
        {
            EntityLump.Erase(index);
            LogMessage("AOT: %s is a Mannpower map; AOT leaves Mannpower out, as its power-ups and grappling hooks are no part of Mann vs. Machine", mapName);
            continue;
        }
        if (script[0] == '\0' || (!StrEqual(classname, "logic_script", false) && !StrEqual(classname, "info_target", false)))
        {
            continue;
        }
        for (int mode = 0; mode < sizeof(g_AotModeScripts); mode++)
        {
            if (StrContains(script, g_AotModeScripts[mode], false) == 0)
            {
                EntityLump.Erase(index);
                LogMessage("AOT: %s runs the game mode script %s; AOT leaves it out, as %s", mapName, script, g_AotModeScriptWhy[mode]);
                break;
            }
        }
    }
}

// A map that starts its objective when a round begins: a logic_auto's
// OnMultiNewRound output enables the payload watcher (pl_chilly picks one of
// its tracks, logic_case) or opens the first stage. On a normal server the
// first round follows a restart after the wait for players, so it fires; in
// Mann vs. Machine the first wave runs with no restart, so it never fired and
// the cart stood disabled the whole wave. AOT gives each such output to the
// same logic_auto's OnMultiNewMap too, which fires once when the map loads
// and not on a later restart, where OnMultiNewRound fires itself.
void AddAotFirstRoundOutputs(const char[] mapName)
{
    char classname[64];
    char key[64];
    char value[512];
    int copied;
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        if (StrEqual(classname, "logic_auto", false))
        {
            int count = entry.Length;
            for (int pair = 0; pair < count; pair++)
            {
                entry.Get(pair, key, sizeof(key), value, sizeof(value));
                if (StrEqual(key, "OnMultiNewRound", false))
                {
                    entry.Append("OnMultiNewMap", value);
                    copied++;
                }
            }
        }
        delete entry;
    }
    if (copied > 0)
    {
        LogMessage("AOT: %s starts %d thing(s) when a round begins (OnMultiNewRound); AOT starts them when the map loads too, as the first wave comes with no new round", mapName, copied);
    }
}
