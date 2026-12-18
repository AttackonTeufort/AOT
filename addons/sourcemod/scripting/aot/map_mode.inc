// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MAP_MODE_INCLUDED
    #endinput
#endif
#define _AOT_MAP_MODE_INCLUDED

// AOT: the game mode a map plays, read from the map itself as it loads
// (OnMapInit), before AOT adds its own Mann vs. Machine logic. The rules are
// TF2's own (CTFGameRules::Activate, which sets m_nGameType), in its order:
//   - robot or player destruction logic, then Mann vs. Machine logic;
//   - "sd_" in the name is Special Delivery (TF2 itself goes by the name);
//   - a flag (item_teamflag) is Capture the Flag;
//   - a cart (team_train_watcher) is Payload, Payload Race with two carts or
//     tf_logic_multiple_escort;
//   - control points: King of the Hill with tf_logic_koth, else attack and
//     defend when only one team owns points at the start, else control
//     points (five points, or all neutral as on Standin);
//   - tf_logic_arena with none of these is Arena; passtime_logic is PASS Time.
// The map's name decides only when none of its entities does. A plugin loaded
// while a map runs reads the map's live entities instead (AOT's own logic
// left out). Once the game rules exist, TF2's m_nGameType and m_bPlayingKoth
// are logged next to it. Included from aot.sp, after map_load.inc.

#define AOT_MAPMODE_UNKNOWN 0
#define AOT_MAPMODE_CTF 1
#define AOT_MAPMODE_CP 2
#define AOT_MAPMODE_AD 3
#define AOT_MAPMODE_KOTH 4
#define AOT_MAPMODE_PAYLOAD 5
#define AOT_MAPMODE_RACE 6
#define AOT_MAPMODE_ARENA 7
#define AOT_MAPMODE_PD 8
#define AOT_MAPMODE_RD 9
#define AOT_MAPMODE_PASSTIME 10
#define AOT_MAPMODE_SD 11
#define AOT_MAPMODE_MVM 12

static const char g_AotMapModeNames[][] = {
    "unknown", "capture the flag", "control points", "attack/defend", "king of the hill", "payload", "payload race",
    "arena", "player destruction", "robot destruction", "pass time", "special delivery", "mann vs. machine"
};

// What the map's entities hold that decides its mode.
enum struct AotMapCounts
{
    int points;
    int redPoints;
    int bluPoints;
    int flags;
    int carts;
    bool koth;
    bool arena;
    bool mvm;
    bool rd;
    bool pd;
    bool passtime;
    bool multipleEscort;
    bool medieval;
}

int g_AotMapMode = AOT_MAPMODE_UNKNOWN;
// "the map", "the name", or "" before the map was read.
char g_AotMapModeFrom[16];
AotMapCounts g_AotMapCounts;

int GetAotMapMode()
{
    if (g_AotMapModeFrom[0] == '\0')
    {
        DetectAotMapModeLive();
    }
    return g_AotMapMode;
}

void GetAotMapModeName(int mode, char[] name, int maxlen)
{
    strcopy(name, maxlen, g_AotMapModeNames[mode >= 0 && mode < sizeof(g_AotMapModeNames) ? mode : 0]);
}

void ForgetAotMapMode()
{
    g_AotMapMode = AOT_MAPMODE_UNKNOWN;
    g_AotMapModeFrom[0] = '\0';
    AotMapCounts empty;
    g_AotMapCounts = empty;
}

void CountAotMapEntity(AotMapCounts counts, const char[] classname, int owner)
{
    if (StrEqual(classname, "team_control_point", false))
    {
        counts.points++;
        counts.redPoints += owner == view_as<int>(TFTeam_Red) ? 1 : 0;
        counts.bluPoints += owner == view_as<int>(TFTeam_Blue) ? 1 : 0;
    }
    else if (StrEqual(classname, "item_teamflag", false))
    {
        counts.flags++;
    }
    else if (StrEqual(classname, "team_train_watcher", false))
    {
        counts.carts++;
    }
    else if (StrEqual(classname, "tf_logic_koth", false))
    {
        counts.koth = true;
    }
    else if (StrEqual(classname, "tf_logic_arena", false))
    {
        counts.arena = true;
    }
    else if (StrEqual(classname, "tf_logic_mann_vs_machine", false))
    {
        counts.mvm = true;
    }
    else if (StrEqual(classname, "tf_logic_robot_destruction", false))
    {
        counts.rd = true;
    }
    else if (StrEqual(classname, "tf_logic_player_destruction", false))
    {
        counts.pd = true;
    }
    else if (StrEqual(classname, "passtime_logic", false))
    {
        counts.passtime = true;
    }
    else if (StrEqual(classname, "tf_logic_multiple_escort", false))
    {
        counts.multipleEscort = true;
    }
    else if (StrEqual(classname, "tf_logic_medieval", false))
    {
        counts.medieval = true;
    }
}

// At OnMapInit, before AOT's own edits: the map's entity lump as it shipped.
void DetectAotMapMode(const char[] mapName)
{
    AotMapCounts counts;
    char classname[64];
    char owner[8];
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        GetAotLumpKey(entry, "point_default_owner", owner, sizeof(owner));
        delete entry;
        CountAotMapEntity(counts, classname, StringToInt(owner));
    }
    // Stripper.smx edits the lump before AOT can, and its old AOT configs added
    // the Mann vs. Machine logic to normal maps (entities.inc).
    if (counts.mvm && FindPluginByFile("Stripper.smx") != null && !IsAotMvmMapName(mapName))
    {
        counts.mvm = false;
    }
    SetAotMapMode(mapName, counts);
}

// The plugin loaded while the map runs: its live entities, AOT's own logic left out.
void DetectAotMapModeLive()
{
    static const char classes[][] = {
        "team_control_point", "item_teamflag", "team_train_watcher", "tf_logic_koth", "tf_logic_arena", "tf_logic_mann_vs_machine",
        "tf_logic_robot_destruction", "tf_logic_player_destruction", "passtime_logic", "tf_logic_multiple_escort", "tf_logic_medieval"
    };
    AotMapCounts counts;
    char name[64];
    for (int index = 0; index < sizeof(classes); index++)
    {
        int entity = -1;
        while ((entity = FindEntityByClassname(entity, classes[index])) != -1)
        {
            GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
            if (StrEqual(name, "aot_logic") || StrEqual(name, AOT_MARKER_NAME))
            {
                continue;
            }
            int owner = index == 0 && HasEntProp(entity, Prop_Data, "m_iDefaultOwner") ? GetEntProp(entity, Prop_Data, "m_iDefaultOwner") : 0;
            CountAotMapEntity(counts, classes[index], owner);
        }
    }
    SetAotMapMode(g_AotMap, counts);
}

// TF2's order (the top of this file).
int DecideAotMapMode(const char[] mapName, AotMapCounts counts)
{
    int mode = counts.arena ? AOT_MAPMODE_ARENA : AOT_MAPMODE_UNKNOWN;
    if (counts.rd || counts.pd)
    {
        mode = counts.rd ? AOT_MAPMODE_RD : AOT_MAPMODE_PD;
    }
    else if (counts.mvm)
    {
        mode = AOT_MAPMODE_MVM;
    }
    else if (StrContains(mapName, "sd_", false) == 0)
    {
        mode = AOT_MAPMODE_SD;
    }
    else if (counts.flags > 0)
    {
        mode = AOT_MAPMODE_CTF;
    }
    else if (counts.carts > 0)
    {
        mode = counts.carts > 1 || counts.multipleEscort ? AOT_MAPMODE_RACE : AOT_MAPMODE_PAYLOAD;
    }
    else if (counts.points > 0 && !counts.arena)
    {
        bool oneSide = (counts.redPoints > 0) != (counts.bluPoints > 0);
        mode = counts.koth ? AOT_MAPMODE_KOTH : (oneSide ? AOT_MAPMODE_AD : AOT_MAPMODE_CP);
    }
    return counts.passtime ? AOT_MAPMODE_PASSTIME : mode;
}

// Only when the map's entities say nothing.
int GuessAotMapModeFromName(const char[] mapName)
{
    static const char prefixes[][] = { "ctf_", "cp_", "tc_", "koth_", "2koth_", "pl_", "plr_", "arena_", "pd_", "rd_", "pass_", "sd_", "mvm_" };
    static const int modes[] = {
        AOT_MAPMODE_CTF, AOT_MAPMODE_CP, AOT_MAPMODE_CP, AOT_MAPMODE_KOTH, AOT_MAPMODE_KOTH, AOT_MAPMODE_PAYLOAD, AOT_MAPMODE_RACE,
        AOT_MAPMODE_ARENA, AOT_MAPMODE_PD, AOT_MAPMODE_RD, AOT_MAPMODE_PASSTIME, AOT_MAPMODE_SD, AOT_MAPMODE_MVM
    };
    for (int index = 0; index < sizeof(prefixes); index++)
    {
        if (StrContains(mapName, prefixes[index], false) == 0)
        {
            return modes[index];
        }
    }
    return AOT_MAPMODE_UNKNOWN;
}

void SetAotMapMode(const char[] mapName, AotMapCounts counts)
{
    g_AotMapCounts = counts;
    g_AotMapMode = DecideAotMapMode(mapName, counts);
    strcopy(g_AotMapModeFrom, sizeof(g_AotMapModeFrom), "the map");
    if (g_AotMapMode == AOT_MAPMODE_UNKNOWN)
    {
        g_AotMapMode = GuessAotMapModeFromName(mapName);
        strcopy(g_AotMapModeFrom, sizeof(g_AotMapModeFrom), "the name");
    }
    char name[32];
    GetAotMapModeName(g_AotMapMode, name, sizeof(name));
    LogMessage("AOT: %s plays %s (read from %s: %d control points, %d owned by RED and %d by BLU at the start, %d flags, %d carts%s%s%s)",
        mapName, name, g_AotMapModeFrom, counts.points, counts.redPoints, counts.bluPoints, counts.flags, counts.carts,
        counts.koth ? ", tf_logic_koth" : "", counts.arena ? ", tf_logic_arena" : "", counts.medieval ? ", medieval" : "");
    AotTrace("map_mode", "map=%s mode=%d from=%s points=%d flags=%d carts=%d koth=%d", mapName, g_AotMapMode, g_AotMapModeFrom, counts.points, counts.flags, counts.carts, counts.koth);
}

// Once the game rules exist (OnConfigsExecuted): what TF2 itself made of the
// map. On a map AOT turned into Mann vs. Machine its game type is MvM (5),
// as AOT added that logic; m_bPlayingKoth still comes from the map's own
// tf_logic_koth.
void LogAotMapModeRules()
{
    int type = GameRules_GetProp("m_nGameType");
    bool koth = GameRules_GetProp("m_bPlayingKoth") != 0;
    bool agrees = koth == g_AotMapCounts.koth;
    LogMessage("AOT: TF2's game rules on %s: game type %d%s, King of the Hill %s, medieval %s; %s the map's own entities",
        g_AotMap, type, type == 5 && g_AotMapMode != AOT_MAPMODE_MVM ? " (Mann vs. Machine, AOT's)" : "", koth ? "on" : "off",
        GameRules_GetProp("m_bPlayingMedieval") ? "on" : "off", agrees ? "agrees with" : "DISAGREES with");
}

// The map is King of the Hill (its own tf_logic_koth), read from the map.
bool IsAotKothMap()
{
    return GetAotMapMode() == AOT_MAPMODE_KOTH;
}

// A Mann vs. Machine map of its own, which AOT leaves as it is.
bool IsAotMvmMap()
{
    return GetAotMapMode() == AOT_MAPMODE_MVM;
}
