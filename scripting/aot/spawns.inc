// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_SPAWNS_INCLUDED
    #endinput
#endif
#define _AOT_SPAWNS_INCLUDED

// AOT: robot spawn points added with the map's entities.
// Where they come from on each kind of map is spawn_pick.inc.
// Included from aot.sp.

#include "spawn_pick.inc"

#define AOT_MAX_SPAWN_COPIES 16
// Every AOT map gets a few points for each spawn name the other missions on
// the server use (spawn_catalog.inc), so a mission switched to later on the
// same map (AOT_LoadMission) finds its spawn points after a lost wave too.
#define AOT_COMMON_SPAWN_COPIES 4
// The spare slots for a mission switched to after the load (spawn_spare.inc).
#define AOT_SPARE_SLOTS 8
// A slot's points carry this number plus the slot as their Hammer ID. It
// comes with the map on every round restart, unlike a name set later, and no
// map's own entities reach it.
// The next AOT_SPARE_SLOTS numbers are the same slots for robots on RED.
#define AOT_SPARE_HAMMER_BASE 2100007300
// AOT's other robot spawn points: this number for robots on BLU, one more for
// robots on RED.
#define AOT_SIDE_HAMMER_BASE 2100007320

void PushAotSpawn(ArrayList origins, ArrayList angles, const char[] origin, const char[] angle)
{
    // The same place twice would put two robots inside each other.
    if (origin[0] == '\0' || origins.FindString(origin) != -1 || origins.Length >= AOT_MAX_SPAWN_COPIES)
    {
        return;
    }
    origins.PushString(origin);
    angles.PushString(angle);
}

// robotsRed: a point for robots on RED, when the humans attack as BLU
// (blu_attack.inc). The Hammer ID says which side it is for, or which spare
// slot it belongs to (spareSlot, spawn_spare.inc).
void AppendAotSpawnEntry(const char[] name, const char[] origin, const char[] angle, bool robotsRed, int spareSlot = -1)
{
    EntityLumpEntry entry = AppendAotLumpEntry("info_player_teamspawn", name);
    entry.Append("TeamNum", robotsRed ? "2" : "3");
    entry.Append("origin", origin);
    entry.Append("angles", angle[0] != '\0' ? angle : "0 0 0");
    char id[16];
    IntToString(spareSlot >= 0 ? AOT_SPARE_HAMMER_BASE + spareSlot + (robotsRed ? AOT_SPARE_SLOTS : 0) : AOT_SIDE_HAMMER_BASE + view_as<int>(robotsRed), id, sizeof(id));
    entry.Append("hammerid", id);
    delete entry;
}

// The spawn names of every mission the map's file lists, so the map can
// switch to any of them (AOT_LoadMission, sm_aot_mission) and keep its robot
// spawns through round restarts. A listed mission with no file adds nothing.
void CollectAotListedSpawnNames(const char[] mapName, StringMap names)
{
    ArrayList missions = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    GetAotMapMissions(mapName, missions);
    char mission[AOT_MAX_MISSION];
    char loadName[AOT_MAX_MISSION];
    for (int index = 0; index < missions.Length; index++)
    {
        missions.GetString(index, mission, sizeof(mission));
        AOT_GetPopfileLoadName(mapName, mission, loadName, sizeof(loadName));
        AOT_CollectSpawnNames(loadName, names);
    }
    delete missions;
}

// A few points for each spawn name the other missions on the server use that
// the map has not got yet (have), up to AOT_MAX_CATALOG_NAMES names.
void AppendAotCatalogSpawns(const char[] mapName, StringMap have, ArrayList origins, ArrayList angles, bool robotsRed)
{
    if (origins.Length == 0)
    {
        return;
    }
    StringMapSnapshot known = GetAotSpawnCatalog().Snapshot();
    char name[64];
    int dummy;
    int added;
    int skipped;
    for (int index = 0; index < known.Length; index++)
    {
        known.GetKey(index, name, sizeof(name));
        if (have.GetValue(name, dummy))
        {
            continue;
        }
        if (added >= AOT_MAX_CATALOG_NAMES)
        {
            skipped++;
            continue;
        }
        AppendAotSpawnCopies(name, origins, angles, AOT_COMMON_SPAWN_COPIES, robotsRed);
        have.SetValue(name, 1);
        added++;
    }
    delete known;
    if (added > 0)
    {
        LogMessage("AOT: %s also gets %d spawn names other missions on this server use", mapName, added);
    }
    if (skipped > 0)
    {
        LogMessage("AOT: %s left out %d more spawn names (limit %d); a mission switched to later that needs one takes the map's spare spawn points", mapName, skipped, AOT_MAX_CATALOG_NAMES);
    }
}

// A robot spawn point named name at each of the first limit robot spawns.
void AppendAotSpawnCopies(const char[] name, ArrayList origins, ArrayList angles, int limit, bool robotsRed, int spareSlot = -1)
{
    char origin[64];
    char angle[64];
    for (int spawn = 0; spawn < origins.Length && spawn < limit; spawn++)
    {
        origins.GetString(spawn, origin, sizeof(origin));
        angles.GetString(spawn, angle, sizeof(angle));
        AppendAotSpawnEntry(name, origin, angle, robotsRed, spareSlot);
    }
}

// The robot spawn points a mission names ("Where spawnbot", "Where
// spawnbot_giant") must be part of the map itself. TF2 looks them up when it
// reads the mission, and it deletes every spawn point a plugin made after
// the map started whenever a round restarts, which is every lost wave (the
// self-test: "spawnbot_giant: none on the map"). So they are added to the
// map's entity list before the entities are made:
//   - "spawnbot": where the map has it. A map with none gets it at the
//     hand-placed points of its map file ([spawns], map_file.inc) and where
//     BLU spawns at the start of a round, so any normal map with a mission
//     can run as AOT without hand-placed spawns. Where the spawn rooms go
//     with a control point and belong to no team (tc_hydro), the rooms of
//     the BLU point farthest from RED's points;
//     With [starts] in the map's file the robots start there instead of
//     in BLU's base;
//   - every other name the map's file places by hand: there;
//   - every other name the mission, or another mission the map's file
//     lists, uses: at the "spawnbot" points;
//   - a few points for each name the server's other missions use
//     (spawn_catalog.inc), and spare points for a name none of them had
//     (spawn_spare.inc).
// With the humans attacking as BLU (blu_attack.inc) the map is read with its
// colors mirrored, so "BLU" above is RED: the robots come from RED's base. The
// map's own robot spawns and the file's hand-placed ones are for robots on
// BLU's side, so they are left out.
// A map the humans can switch sides on gets the points of both sides; those
// of the side not played go as TF2 makes them (side_live.inc).
void AppendAotSpawns(const char[] mapName, const char[] popfile, const char[] planned = "")
{
    if (g_AotBothSides)
    {
        AppendAotSideSpawns(mapName, popfile, planned, !IsAotBluAttack());
    }
    AppendAotSideSpawns(mapName, popfile, planned, IsAotBluAttack());
}

// The robot spawn points of one side.
void AppendAotSideSpawns(const char[] mapName, const char[] popfile, const char[] planned, bool attack)
{
    StringMap names = new StringMap();
    AOT_CollectSpawnNames(popfile, names);
    if (planned[0] != '\0')
    {
        AOT_CollectSpawnNames(planned, names);
    }
    CollectAotListedSpawnNames(mapName, names);
    StringMap have = new StringMap();
    ArrayList botOrigins = new ArrayList(ByteCountToCells(64));
    ArrayList botAngles = new ArrayList(ByteCountToCells(64));
    // BLU's own spawn points: first the ones no control point unlocks.
    ArrayList homeOrigins = new ArrayList(ByteCountToCells(64));
    ArrayList homeAngles = new ArrayList(ByteCountToCells(64));
    // The ones a control point unlocks, with that point's name. On a
    // five-point map BLU's first spawn room belongs to BLU's last point and
    // the forward rooms to the middle and to RED's points; the robots must
    // come from the first room, not from a forward room next to the mercs.
    ArrayList laterOrigins = new ArrayList(ByteCountToCells(64));
    ArrayList laterAngles = new ArrayList(ByteCountToCells(64));
    ArrayList laterPoints = new ArrayList(ByteCountToCells(64));
    StringMap bluePoints = new StringMap();
    // Spawn points of no team that belong to whoever holds their control
    // point (every spawn room on tc_hydro), with the points' places.
    ArrayList ownerOrigins = new ArrayList(ByteCountToCells(64));
    ArrayList ownerAngles = new ArrayList(ByteCountToCells(64));
    ArrayList ownerPoints = new ArrayList(ByteCountToCells(64));
    StringMap pointOrigins = new StringMap();
    ArrayList redPoints = new ArrayList(ByteCountToCells(64));
    // Spawn points that are BLU's in one round of a map with rounds
    // (round_bluespawn), and each round's priority. They may be of no team
    // (cp_premuda), be RED's in another round (cp_dustbowl's, with the colors
    // mirrored) or wait disabled for the round's start. Whatever team the map
    // gives them, the round makes them BLU's.
    ArrayList roundOrigins = new ArrayList(ByteCountToCells(64));
    ArrayList roundAngles = new ArrayList(ByteCountToCells(64));
    ArrayList roundNames = new ArrayList(ByteCountToCells(64));
    StringMap roundPriority = new StringMap();

    char key[64];
    char value[256];
    char classname[64];
    char targetname[64];
    char origin[64];
    char angle[64];
    char controlPoint[64];
    int length = EntityLump.Length();
    for (int index = 0; index < length; index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        classname[0] = '\0';
        targetname[0] = '\0';
        origin[0] = '\0';
        angle[0] = '\0';
        controlPoint[0] = '\0';
        int team;
        int defaultOwner;
        bool disabled;
        // Placed by a plugin (AOT_AddSpawnPoint): not one of BLU's own rooms.
        bool placed;
        // AOT's own, of the other side's robots.
        bool otherSide;
        char roundBlue[64];
        // RED's in a round (round_redspawn): plr_hightower's RED rooms are
        // TeamNum BLU in the map and become RED's only when the round starts.
        char roundRedName[64];
        int priority;
        for (int pair = 0; pair < entry.Length; pair++)
        {
            entry.Get(pair, key, sizeof(key), value, sizeof(value));
            if (StrEqual(key, "classname", false)) strcopy(classname, sizeof(classname), value);
            else if (StrEqual(key, "targetname", false)) strcopy(targetname, sizeof(targetname), value);
            else if (StrEqual(key, "origin", false)) strcopy(origin, sizeof(origin), value);
            else if (StrEqual(key, "angles", false)) strcopy(angle, sizeof(angle), value);
            else if (StrEqual(key, "TeamNum", false)) team = StringToInt(value);
            else if (StrEqual(key, "StartDisabled", false)) disabled = StringToInt(value) != 0;
            else if (StrEqual(key, "controlpoint", false)) strcopy(controlPoint, sizeof(controlPoint), value);
            else if (StrEqual(key, "point_default_owner", false)) defaultOwner = StringToInt(value);
            else if (StrEqual(key, "hammerid", false))
            {
                int hammer = StringToInt(value);
                placed = hammer == AOT_PLACED_SPAWN_ID;
                otherSide = GetAotSpawnIdSide(hammer) != 0;
            }
            else if (StrEqual(key, "round_bluespawn", false)) strcopy(roundBlue, sizeof(roundBlue), value);
            else if (StrEqual(key, "round_redspawn", false)) strcopy(roundRedName, sizeof(roundRedName), value);
            else if (StrEqual(key, "cpr_priority", false)) priority = StringToInt(value);
        }
        delete entry;
        if (attack)
        {
            team = team >= 2 ? 5 - team : team;
            defaultOwner = defaultOwner >= 2 ? 5 - defaultOwner : defaultOwner;
            strcopy(value, sizeof(value), roundBlue);
            strcopy(roundBlue, sizeof(roundBlue), roundRedName);
            strcopy(roundRedName, sizeof(roundRedName), value);
        }
        bool roundRed = roundRedName[0] != '\0';
        if (StrEqual(classname, "team_control_point_round", false))
        {
            if (targetname[0] != '\0')
            {
                roundPriority.SetValue(targetname, priority);
            }
            continue;
        }
        if (StrEqual(classname, "team_control_point", false))
        {
            if (defaultOwner == view_as<int>(TFTeam_Blue) && targetname[0] != '\0')
            {
                bluePoints.SetValue(targetname, 1);
            }
            if (targetname[0] != '\0')
            {
                pointOrigins.SetString(targetname, origin);
            }
            if (defaultOwner == view_as<int>(TFTeam_Red))
            {
                redPoints.PushString(origin);
            }
            continue;
        }
        if (!StrEqual(classname, "info_player_teamspawn", false) || otherSide)
        {
            continue;
        }
        // The map's robot points are for robots on BLU's side.
        if (targetname[0] != '\0' && !(attack && strncmp(targetname, "spawnbot", 8, false) == 0))
        {
            have.SetValue(targetname, 1);
        }
        if (roundBlue[0] != '\0' && !placed && origin[0] != '\0')
        {
            roundOrigins.PushString(origin);
            roundAngles.PushString(angle);
            roundNames.PushString(roundBlue);
        }
        if (StrEqual(targetname, "spawnbot"))
        {
            if (!attack)
            {
                PushAotSpawn(botOrigins, botAngles, origin, angle);
            }
        }
        else if (team == view_as<int>(TFTeam_Blue) && !roundRed && !disabled && !placed)
        {
            if (controlPoint[0] == '\0')
            {
                PushAotSpawn(homeOrigins, homeAngles, origin, angle);
            }
            else if (origin[0] != '\0' && laterOrigins.FindString(origin) == -1)
            {
                laterOrigins.PushString(origin);
                laterAngles.PushString(angle);
                laterPoints.PushString(controlPoint);
            }
        }
        else if (team == 0 && roundBlue[0] == '\0' && controlPoint[0] != '\0' && !roundRed && !disabled && !placed && origin[0] != '\0' && ownerOrigins.FindString(origin) == -1)
        {
            ownerOrigins.PushString(origin);
            ownerAngles.PushString(angle);
            ownerPoints.PushString(controlPoint);
        }
    }
    // A map with robot spawns of its own (an MvM-style map) keeps them as
    // they are. Any other map gets its hand-placed points and BLU's own
    // spawn rooms.
    bool mapHasSpawnbot = botOrigins.Length > 0;
    int placed = attack ? 0 : AppendAotMapSpawns(mapName, botOrigins, botAngles, have, mapHasSpawnbot);
    if (!mapHasSpawnbot)
    {
        // The map's file can say where they start, there and nowhere else.
        // On a map with rounds, BLU's spawn points of the first one: those
        // of the later rounds are far from the points played now.
        if (ReadAotMapStarts(mapName, attack, homeOrigins, homeAngles) == 0) PickAotRoundSpawns(roundOrigins, roundAngles, roundNames, roundPriority, homeOrigins, homeAngles);
        // Else the spawn points of a control point BLU holds at the start;
        // all of them only when the map has none of those.
        int dummyOwner;
        for (int pass = 0; pass < 2 && homeOrigins.Length == 0; pass++)
        {
            for (int index = 0; index < laterOrigins.Length; index++)
            {
                laterPoints.GetString(index, controlPoint, sizeof(controlPoint));
                if (pass == 0 && !bluePoints.GetValue(controlPoint, dummyOwner))
                {
                    continue;
                }
                laterOrigins.GetString(index, origin, sizeof(origin));
                laterAngles.GetString(index, angle, sizeof(angle));
                PushAotSpawn(homeOrigins, homeAngles, origin, angle);
            }
        }
        if (homeOrigins.Length == 0)
        {
            PickAotOwnerSpawns(ownerOrigins, ownerAngles, ownerPoints, bluePoints, pointOrigins, redPoints, homeOrigins, homeAngles);
        }
        ArrayList fromOrigins = homeOrigins;
        ArrayList fromAngles = homeAngles;
        for (int index = 0; index < fromOrigins.Length; index++)
        {
            fromOrigins.GetString(index, origin, sizeof(origin));
            fromAngles.GetString(index, angle, sizeof(angle));
            AppendAotSpawnEntry("spawnbot", origin, angle, attack);
            PushAotSpawn(botOrigins, botAngles, origin, angle);
        }
        if (botOrigins.Length > 0)
        {
            have.SetValue("spawnbot", 1);
            LogMessage("AOT: %s has no robot spawns of its own; the robots come from %d hand-placed and %d %s spawn points", mapName, placed, botOrigins.Length - placed, attack ? "RED" : "BLU");
        }
        else
        {
            LogError("AOT: %s has no robot spawns and no %s spawn points to use", mapName, attack ? "RED" : "BLU");
        }
    }

    StringMapSnapshot snapshot = names.Snapshot();
    char name[64];
    int dummy;
    for (int index = 0; index < snapshot.Length; index++)
    {
        snapshot.GetKey(index, name, sizeof(name));
        if (have.GetValue(name, dummy))
        {
            continue;
        }
        AppendAotSpawnCopies(name, botOrigins, botAngles, botOrigins.Length, attack);
        if (botOrigins.Length > 0)
        {
            LogMessage("AOT: mission %s needs spawn point %s; added at the %d robot spawns", popfile, name, botOrigins.Length);
        }
        have.SetValue(name, 1);
    }
    delete snapshot;
    AppendAotCatalogSpawns(mapName, have, botOrigins, botAngles, attack);
    AppendAotSpareSpawns(botOrigins, botAngles, attack);
    delete names;
    delete have;
    delete botOrigins;
    delete botAngles;
    delete homeOrigins;
    delete homeAngles;
    delete laterOrigins;
    delete laterAngles;
    delete laterPoints;
    delete bluePoints;
    delete ownerOrigins;
    delete ownerAngles;
    delete ownerPoints;
    delete pointOrigins;
    delete redPoints;
    delete roundOrigins;
    delete roundAngles;
    delete roundNames;
    delete roundPriority;
}
