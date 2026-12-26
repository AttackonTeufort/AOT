// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MAP_MODE_INCLUDED
    #endinput
#endif
#define _AOT_MAP_MODE_INCLUDED

// AOT: the game mode a map plays, read from the map itself as it loads
// (OnMapInit), before AOT adds its own Mann vs. Machine logic. The rules are
// TF2's own (CTFGameRules::Activate, which sets m_nGameType), in its order:
//   - robot or player destruction logic, then Mann vs. Machine logic. Not a
//     player destruction logic on a map with control points and no capture
//     zone: cp_cowerhouse and arena_lumberyard_event have it for their HUD
//     only, there is nowhere to bring a pickup, and the points win;
//   - "sd_" in the name is Special Delivery (TF2 itself goes by the name);
//   - a flag (item_teamflag) is Capture the Flag, but not on a "cp_" map with
//     control points: the flag of cp_carrier only makes its taker the Carrier,
//     who captures the points;
//   - a cart (team_train_watcher) is Payload; Payload Race with
//     tf_logic_multiple_escort, as TF2 has it, or with carts of both teams
//     (a map with several stages has one cart of the same team for each, as
//     Gold Rush does, and stays Payload). A cart follows a track: a watcher
//     with no start node only makes something glow (Snowplow's train, the
//     Krampus) and is no cart;
//   - control points: King of the Hill with tf_logic_koth, else attack and
//     defend when only one team owns points at the start (in stages when it
//     has several team_control_point_round, as Dustbowl), else Territorial
//     Control when both teams own points and there are several rounds (Hydro),
//     else control points (five points, or all neutral as on Standin);
//   - tf_logic_arena with none of these is Arena; passtime_logic is PASS Time.
// Special Delivery goes by the name as in TF2, and the map's neutral
// Australium and capture zone confirm it in the log. On top of the mode the
// map can have its variants: stages, flags and points together (hybrid),
// Medieval, Mannpower, or a script mode (Versus Saxton Hale, Zombie
// Infection), which AOT leaves out as #71 decided (entities.inc).
// The map's name decides only when none of its entities does. A plugin loaded
// while a map runs reads the map's live entities instead (AOT's own logic
// left out). Once the game rules exist, TF2's m_nGameType and m_bPlayingKoth
// are logged next to it, and each round start checks the round against it
// (map_mode_round.inc). Every part of AOT asks this file for the mode: no
// other part goes by the map's name. Included from aot.sp, after map_load.inc.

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
#define AOT_MAPMODE_TC 13

// The map's variants, on top of its mode (GetAotMapVariants).
#define AOT_MAPVARIANT_STAGES 1
#define AOT_MAPVARIANT_HYBRID 2
#define AOT_MAPVARIANT_MEDIEVAL 4
#define AOT_MAPVARIANT_MANNPOWER 8
#define AOT_MAPVARIANT_VSH 16
#define AOT_MAPVARIANT_ZI 32

static const char g_AotMapModeNames[][] = {
    "unknown", "capture the flag", "control points", "attack/defend", "king of the hill", "payload", "payload race",
    "arena", "player destruction", "robot destruction", "pass time", "special delivery", "mann vs. machine",
    "territorial control"
};

// What the map's entities hold that decides its mode.
enum struct AotMapCounts
{
    int points;
    int redPoints;
    int bluPoints;
    int flags;
    int neutralFlags;
    int captureZones;
    int carts;
    int redCarts;
    int bluCarts;
    int rounds;
    bool koth;
    bool arena;
    bool mvm;
    bool rd;
    bool pd;
    bool passtime;
    bool multipleEscort;
    bool medieval;
    bool mannpower;
    // AOT_MAPVARIANT_VSH or _ZI when the map runs that mode's script.
    int script;
}

int g_AotMapMode = AOT_MAPMODE_UNKNOWN;
// "the map", "the name", "neither" (no mode found), or "" before the map was read.
char g_AotMapModeFrom[16];
AotMapCounts g_AotMapCounts;
int g_AotMapVariants;

#include "map_mode_round.inc"

// The mode being played: the map's, as the round being played has it
// (map_mode_round.inc).
int GetAotMapMode()
{
    if (g_AotMapModeFrom[0] == '\0')
    {
        DetectAotMapModeLive();
    }
    return g_AotRoundMode != AOT_MAPMODE_UNKNOWN ? g_AotRoundMode : g_AotMapMode;
}

// The map being played was read (at its load, or live).
bool IsAotMapModeKnown()
{
    return g_AotMapModeFrom[0] != '\0';
}

void GetAotMapModeName(int mode, char[] name, int maxlen)
{
    strcopy(name, maxlen, g_AotMapModeNames[mode >= 0 && mode < sizeof(g_AotMapModeNames) ? mode : 0]);
}

void ForgetAotMapMode()
{
    g_AotMapMode = AOT_MAPMODE_UNKNOWN;
    g_AotMapModeFrom[0] = '\0';
    g_AotMapVariants = 0;
    ResetAotMapModeRound();
    AotMapCounts empty;
    g_AotMapCounts = empty;
}

// owner: a point's first owner, else the entity's team; script: its vscripts.
// track: a watcher's start node.
void CountAotMapEntity(AotMapCounts counts, const char[] classname, int owner, const char[] script = "", const char[] track = "")
{
    if (script[0] != '\0')
    {
        CountAotMapScript(counts, script);
    }
    if (StrEqual(classname, "team_control_point", false))
    {
        counts.points++;
        counts.redPoints += owner == view_as<int>(TFTeam_Red) ? 1 : 0;
        counts.bluPoints += owner == view_as<int>(TFTeam_Blue) ? 1 : 0;
    }
    else if (StrEqual(classname, "item_teamflag", false))
    {
        counts.flags++;
        counts.neutralFlags += owner == 0 ? 1 : 0;
    }
    else if (StrEqual(classname, "func_capturezone", false))
    {
        counts.captureZones++;
    }
    else if (StrEqual(classname, "team_train_watcher", false))
    {
        if (track[0] == '\0')
        {
            return;
        }
        counts.carts++;
        counts.redCarts += owner == view_as<int>(TFTeam_Red) ? 1 : 0;
        counts.bluCarts += owner == view_as<int>(TFTeam_Blue) ? 1 : 0;
    }
    else if (StrEqual(classname, "team_control_point_round", false))
    {
        counts.rounds++;
    }
    else if (StrEqual(classname, "tf_logic_mannpower", false))
    {
        counts.mannpower = true;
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

// The folders of the script modes' scripts (entities.inc leaves them out).
void CountAotMapScript(AotMapCounts counts, const char[] script)
{
    if (StrContains(script, "vssaxtonhale/", false) != -1 || StrContains(script, "hell_of_a_mann/", false) != -1)
    {
        counts.script = AOT_MAPVARIANT_VSH;
    }
    else if (StrContains(script, "infection/", false) != -1)
    {
        counts.script = AOT_MAPVARIANT_ZI;
    }
}

// At OnMapInit, before AOT's own edits: the map's entity lump as it shipped.
void DetectAotMapMode(const char[] mapName)
{
    AotMapCounts counts;
    char classname[64];
    char owner[8];
    char script[PLATFORM_MAX_PATH];
    char track[64];
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        bool point = StrEqual(classname, "team_control_point", false);
        GetAotLumpKey(entry, point ? "point_default_owner" : "TeamNum", owner, sizeof(owner));
        GetAotLumpKey(entry, "vscripts", script, sizeof(script));
        GetAotLumpKey(entry, "start_node", track, sizeof(track));
        delete entry;
        CountAotMapEntity(counts, classname, StringToInt(owner), script, track);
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
        "tf_logic_robot_destruction", "tf_logic_player_destruction", "passtime_logic", "tf_logic_multiple_escort", "tf_logic_medieval",
        "func_capturezone", "team_control_point_round", "tf_logic_mannpower", "logic_script"
    };
    AotMapCounts counts;
    char name[64];
    char track[64];
    char script[PLATFORM_MAX_PATH];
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
            int owner = index == 0 ? GetAotEntInt(entity, "m_iDefaultOwner") : GetAotEntInt(entity, "m_iTeamNum");
            script[0] = '\0';
            if (HasEntProp(entity, Prop_Data, "m_iszVScripts"))
            {
                GetEntPropString(entity, Prop_Data, "m_iszVScripts", script, sizeof(script));
            }
            GetAotWatcherStart(entity, track, sizeof(track));
            CountAotMapEntity(counts, classes[index], owner, script, track);
        }
    }
    SetAotMapMode(g_AotMap, counts);
}

int GetAotEntInt(int entity, const char[] prop)
{
    return HasEntProp(entity, Prop_Data, prop) ? GetEntProp(entity, Prop_Data, prop) : 0;
}

// TF2's order (the top of this file).
int DecideAotMapMode(const char[] mapName, AotMapCounts counts)
{
    int mode = counts.arena ? AOT_MAPMODE_ARENA : AOT_MAPMODE_UNKNOWN;
    if (counts.rd || (counts.pd && (counts.captureZones > 0 || counts.points == 0)))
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
    else if (counts.flags > 0 && (counts.points == 0 || StrContains(mapName, "cp_", false) != 0))
    {
        mode = AOT_MAPMODE_CTF;
    }
    else if (counts.carts > 0)
    {
        bool bothTeams = counts.redCarts > 0 && counts.bluCarts > 0;
        mode = counts.multipleEscort || bothTeams ? AOT_MAPMODE_RACE : AOT_MAPMODE_PAYLOAD;
    }
    else if (counts.points > 0 && !counts.arena)
    {
        // arena_afterlife's own script plays Arena without TF2's logic: one point
        // of nobody's. Read as control points it had no point to win a wave with.
        bool arena = StrContains(mapName, "arena_", false) == 0 && counts.points == 1 && !counts.koth && counts.redPoints + counts.bluPoints == 0;
        mode = arena ? AOT_MAPMODE_ARENA : DecideAotPointMode(counts.koth, counts.redPoints, counts.bluPoints, counts.rounds);
    }
    return counts.passtime ? AOT_MAPMODE_PASSTIME : mode;
}

// A map whose objective is control points, from the points' first owners. A
// hill is nobody's at the start: cp_sulfur has the King of the Hill logic for
// its two clocks only, and BLU takes four points of RED's.
int DecideAotPointMode(bool koth, int redPoints, int bluPoints, int rounds)
{
    bool oneSided = (redPoints > 0) != (bluPoints > 0);
    if (koth && (!oneSided || redPoints + bluPoints == 1))
    {
        return AOT_MAPMODE_KOTH;
    }
    if (oneSided)
    {
        return AOT_MAPMODE_AD;
    }
    return redPoints > 0 && rounds > 1 ? AOT_MAPMODE_TC : AOT_MAPMODE_CP;
}

// Only when the map's entities say nothing.
int GuessAotMapModeFromName(const char[] mapName)
{
    static const char prefixes[][] = { "ctf_", "cp_", "tc_", "koth_", "2koth_", "pl_", "plr_", "arena_", "pd_", "rd_", "pass_", "sd_", "mvm_" };
    static const int modes[] = {
        AOT_MAPMODE_CTF, AOT_MAPMODE_CP, AOT_MAPMODE_TC, AOT_MAPMODE_KOTH, AOT_MAPMODE_KOTH, AOT_MAPMODE_PAYLOAD, AOT_MAPMODE_RACE,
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
        strcopy(g_AotMapModeFrom, sizeof(g_AotMapModeFrom), g_AotMapMode != AOT_MAPMODE_UNKNOWN ? "the name" : "neither");
    }
    g_AotMapVariants = DecideAotMapVariants(mapName, counts, g_AotMapMode);
    char name[32];
    char variants[160];
    GetAotMapModeName(g_AotMapMode, name, sizeof(name));
    DescribeAotMapVariants(mapName, counts, g_AotMapVariants, variants, sizeof(variants));
    char source[48];
    FormatEx(source, sizeof(source), g_AotMapMode != AOT_MAPMODE_UNKNOWN ? "read from %s" : "no mode in the map or its name", g_AotMapModeFrom);
    LogMessage("AOT: %s plays %s%s (%s: %d control points, %d owned by RED and %d by BLU at the start, %d rounds, %d flags, %d carts (%d RED, %d BLU)%s%s%s)",
        mapName, name, variants, source, counts.points, counts.redPoints, counts.bluPoints, counts.rounds, counts.flags, counts.carts,
        counts.redCarts, counts.bluCarts, counts.koth ? ", tf_logic_koth" : "", counts.arena ? ", tf_logic_arena" : "",
        counts.multipleEscort ? ", tf_logic_multiple_escort" : "");
    AotTrace("map_mode", "map=%s mode=%d variants=%d from=%s points=%d rounds=%d flags=%d carts=%d red_carts=%d blu_carts=%d koth=%d",
        mapName, g_AotMapMode, g_AotMapVariants, g_AotMapModeFrom, counts.points, counts.rounds, counts.flags, counts.carts, counts.redCarts, counts.bluCarts, counts.koth);
}

int DecideAotMapVariants(const char[] mapName, AotMapCounts counts, int mode)
{
    int variants = counts.rounds > 1 ? AOT_MAPVARIANT_STAGES : 0;
    variants |= mode == AOT_MAPMODE_CTF && counts.points > 0 ? AOT_MAPVARIANT_HYBRID : 0;
    variants |= counts.medieval ? AOT_MAPVARIANT_MEDIEVAL : 0;
    variants |= counts.mannpower ? AOT_MAPVARIANT_MANNPOWER : 0;
    int script = counts.script;
    if (script == 0)
    {
        // The script's own maps, when the script came from elsewhere (a VScript plugin).
        script = StrContains(mapName, "vsh_", false) == 0 ? AOT_MAPVARIANT_VSH : (StrContains(mapName, "zi_", false) == 0 ? AOT_MAPVARIANT_ZI : 0);
    }
    return variants | script;
}

// ", in 3 stages, medieval" and so on, for the log.
void DescribeAotMapVariants(const char[] mapName, AotMapCounts counts, int variants, char[] text, int maxlen)
{
    text[0] = '\0';
    if (variants & AOT_MAPVARIANT_STAGES)
    {
        Format(text, maxlen, "%s, in %d stages", text, counts.rounds);
    }
    if (variants & AOT_MAPVARIANT_HYBRID)
    {
        Format(text, maxlen, "%s, with control points too (hybrid)", text);
    }
    if (variants & AOT_MAPVARIANT_MEDIEVAL)
    {
        Format(text, maxlen, "%s, medieval", text);
    }
    if (variants & AOT_MAPVARIANT_MANNPOWER)
    {
        Format(text, maxlen, "%s, Mannpower", text);
    }
    if (variants & (AOT_MAPVARIANT_VSH | AOT_MAPVARIANT_ZI))
    {
        Format(text, maxlen, "%s, a %s map (%s)", text, variants & AOT_MAPVARIANT_VSH ? "Versus Saxton Hale" : "Zombie Infection",
            counts.script != 0 ? "its script" : "its name");
    }
    if (StrContains(mapName, "sd_", false) == 0)
    {
        bool confirmed = counts.neutralFlags > 0 && counts.captureZones > 0;
        Format(text, maxlen, "%s, %s", text, confirmed ? "confirmed by its neutral Australium and capture zone" : "by its name only: no neutral flag and capture zone");
    }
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

// AOT_MAPVARIANT_ bits of the map.
stock int GetAotMapVariants()
{
    GetAotMapMode();
    return g_AotMapVariants;
}

// An attack/defend map that keeps time with a hill's two clocks (cp_sulfur).
bool IsAotClockedAttackMap()
{
    return GetAotMapMode() == AOT_MAPMODE_AD && g_AotMapCounts.koth;
}

// The map has a cart, in the round being played or in another one.
bool HasAotMapCart()
{
    GetAotMapMode();
    return g_AotMapCounts.carts > 0;
}

// The round being played is about the map's cart. Not on a map without one,
// nor in the control point part of a mixed map (map_mode_round.inc).
bool IsAotCartRound()
{
    return HasAotMapCart() && (!g_AotPointRound || CountAotLiveCarts() > 0);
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
