// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MAP_LOAD_INCLUDED
    #endinput
#endif
#define _AOT_MAP_LOAD_INCLUDED

// AOT: turning a normal map into Mann vs. Machine while it loads (OnMapInit),
// before its entities exist, and the helpers for the map's entity list.
// Included from aot.sp.

// ---- The map's entity list (EntityLump) ------------------------------------------

// The place of the first entry of this class in the map's entity list, or -1.
int FindAotLumpEntry(const char[] classname)
{
    char value[64];
    int count = EntityLump.Length();
    for (int index = 0; index < count; index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        bool match = entry.GetNextKey("classname", value, sizeof(value)) != -1 && StrEqual(value, classname, false);
        delete entry;
        if (match)
        {
            return index;
        }
    }
    return -1;
}

// A new entry at the end of the map's entity list, with its class and name.
// The caller adds the other keys and deletes the handle.
EntityLumpEntry AppendAotLumpEntry(const char[] classname, const char[] targetname)
{
    EntityLumpEntry entry = EntityLump.Get(EntityLump.Append());
    entry.Append("classname", classname);
    entry.Append("targetname", targetname);
    return entry;
}

// A key of an entry, or "" when it has none.
void GetAotLumpKey(EntityLumpEntry entry, const char[] key, char[] value, int maxlen)
{
    if (entry.GetNextKey(key, value, maxlen) == -1)
    {
        value[0] = '\0';
    }
}

// ---- The map edits ---------------------------------------------------------------

// TF2 decides whether a map is Mann vs. Machine while the map loads: it looks
// for a tf_logic_mann_vs_machine among the map's own entities. One made after
// the map has started comes too late; the map stays CTF or control points,
// with no waves (the self-test: "game rules are not in Mann vs. Machine
// mode", "the game has no waves"). So for a map with an AOT mission the
// entity is added to the map's entity list before the entities are made,
// together with the robot spawns and the map's other AOT edits.
// raw is the name the engine loads the map by, for its navigation mesh.
void AppendAotLogic(const char[] mapName, const char[] raw)
{
    g_AotMapSwapped = false;
    g_AotBluAttack = false;
    g_AotBothSides = false;
    SetAotLoadedSide();
    if (IsAotMvmMap() || !g_CvarAotEnabled.BoolValue)
    {
        return;
    }
    LogAotMapFileProblems(mapName);
    char loadName[AOT_MAX_MISSION];
    char plannedLoad[AOT_MAX_MISSION];
    if (!PlanAotMission(mapName, loadName, plannedLoad, sizeof(loadName)))
    {
        return;
    }
    // Robots cannot walk without a mesh (nav.inc). With humans on BLU they
    // start in RED's base, attacking or on the map loaded reversed.
    bool blu = WantsAotBluLoad();
    bool walkable = CheckAotNavMesh(raw, mapName, blu);
    // A mesh of one base only (ctf_hellfire): a random side is the one whose
    // robots can walk.
    if (!walkable && IsAotNavForOtherSide() && GetAotSettledSide() == 0)
    {
        blu = !blu;
        LogMessage("AOT: %s has a navigation mesh for the robots of the other side, so the humans play %s", mapName, blu ? "BLU" : "RED");
        walkable = CheckAotNavMesh(raw, mapName, blu);
    }
    if (!walkable)
    {
        g_AotPopfile[0] = '\0';
        return;
    }
    g_AotPlanned = true;
    // Decided before the edits: the robot spawns and the upgrade stations
    // depend on it. Humans on BLU attack from BLU's base, or defend it on the
    // map loaded reversed (aot_blu_role).
    g_AotBluAttack = blu && WantsAotBluAttack();
    g_AotMapSwapped = blu && !g_AotBluAttack;
    SetAotLoadedSide();
    g_AotBothSides = CanAotLoadBothSides();
    WarnAotStripperLoaded();
    RemoveAotMapEntities(mapName);
    RemoveAotModeScripts(mapName);
    AddAotFirstRoundOutputs(mapName);
    // Other plugins make their own edits now: after the removals, and before
    // the robot spawns are placed, so a "spawnbot" they add counts as the
    // map's own.
    Call_StartForward(g_AotMapEditForward);
    Call_PushString(mapName);
    Call_Finish();
    AppendAotSpawns(mapName, loadName, plannedLoad);
    AppendAotUpgradeStations(mapName);
    if (FindAotLumpEntry("tf_logic_mann_vs_machine") == -1)
    {
        EntityLumpEntry logic = AppendAotLumpEntry("tf_logic_mann_vs_machine", "aot_logic");
        delete logic;
    }
    // Last: AOT's own spawns and stations change sides with the map's.
    if (g_AotMapSwapped)
    {
        SwapAotMapTeams(mapName);
    }
    LogMessage("AOT: %s loads as Mann vs. Machine for mission %s", mapName, g_AotPopfile);
}

// A normal map has no upgrade station, so on AOT nobody could spend credits.
// As Potato's MvM plugins did, every RED resupply cabinet (func_regenerate)
// gets a func_upgradestation on the same brush: touching the cabinet opens
// the upgrade menu. When the mode lets humans play on BLU, BLU's cabinets get
// one too, for them (blu_upgrades.inc). A map that loads reversed
// (map_swap.inc) has its humans on BLU in RED's base: RED's cabinets get BLU's
// stations, and the robots' cabinets none. Added with the map's entities, like
// the MvM logic, so it exists only on an AOT map and TF2 keeps it through
// round restarts.
#define AOT_RED_UPGRADES_NAME "aot_upgrades"
#define AOT_BLU_UPGRADES_NAME "aot_upgrades_blu"

void AppendAotUpgradeStations(const char[] mapName)
{
    if (FindAotLumpEntry("func_upgradestation") != -1)
    {
        // The map has its own.
        return;
    }
    bool blu = AotCvarAllowsBluHumans() && !g_AotMapSwapped;
    char classname[64];
    char team[8];
    char model[16];
    char origin[64];
    char angles[64];
    int added[2];
    // The entries added below come after count and are not read again.
    int count = EntityLump.Length();
    for (int index = 0; index < count; index++)
    {
        EntityLumpEntry existing = EntityLump.Get(index);
        GetAotLumpKey(existing, "classname", classname, sizeof(classname));
        GetAotLumpKey(existing, "TeamNum", team, sizeof(team));
        GetAotLumpKey(existing, "model", model, sizeof(model));
        GetAotLumpKey(existing, "origin", origin, sizeof(origin));
        GetAotLumpKey(existing, "angles", angles, sizeof(angles));
        delete existing;
        // A cabinet for any team (TeamNum 0) is RED's too: pl_upward's first
        // RED spawn room has one, and players found no upgrade station there.
        int cabinetTeam = StringToInt(team);
        bool forBlu = cabinetTeam == view_as<int>(TFTeam_Blue);
        bool forRed = cabinetTeam == view_as<int>(TFTeam_Red) || cabinetTeam == view_as<int>(TFTeam_Unassigned);
        if (!StrEqual(classname, "func_regenerate", false) || model[0] != '*' || !(forRed || (forBlu && blu)))
        {
            continue;
        }
        EntityLumpEntry entry = AppendAotLumpEntry("func_upgradestation", forBlu || g_AotMapSwapped ? AOT_BLU_UPGRADES_NAME : AOT_RED_UPGRADES_NAME);
        entry.Append("model", model);
        entry.Append("start_disabled", "0");
        if (origin[0] != '\0')
        {
            entry.Append("origin", origin);
        }
        if (angles[0] != '\0')
        {
            entry.Append("angles", angles);
        }
        delete entry;
        added[forBlu || g_AotMapSwapped ? 1 : 0]++;
    }
    LogMessage("AOT: %s gets upgrade stations on %d RED and %d BLU resupply cabinets", mapName, added[0], added[1]);
}
