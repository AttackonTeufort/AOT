// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MAP_SWAP_INCLUDED
    #endinput
#endif
#define _AOT_MAP_SWAP_INCLUDED

// AOT: the reversed map. In team mode with the humans on BLU, the map loads
// with its two teams swapped: while it loads (OnMapInit), after AOT's own
// edits, every team in the map's entity list changes sides. The robots then
// spawn where they always do, at the attackers' spawn points, push the same
// cart along the same track and take the same points, only as RED; the humans
// defend the defenders' base as BLU. No map needs a file of its own for it:
// Payload, attack/defend and symmetric control points, CTF and King of the
// Hill all reverse the same way.
// What changes sides:
//   - every "TeamNum" (spawn points and rooms, the respawn room force fields,
//     doors' team filters, resupply cabinets, the cart's watcher, flags,
//     capture zones, a game_round_win, placed buildings);
//   - control points: the owner at the start and every per-team setting
//     (team_cancap_2 and team_cancap_3 of a capture area, icons, previous
//     points);
//   - the map's logic: outputs named for a team (OnCapTeam1, OnWonByTeam2),
//     inputs named for one (SetRedTeamRespawnWaveTime, SetBlueTeamRole) and
//     a team number given to SetTeam, SetOwner, SetTeamCanCap or SetWinner;
//   - which round a spawn point belongs to (round_redspawn, round_bluespawn).
// A map's VScript cannot be read here; such a map is logged.
// A switch to or from this side loads the map again, so the mission starts
// over from wave 1 (team_side.inc). A switch to an attacking BLU does not
// (side_live.inc). Included from aot.sp, after team_side.inc.

// ---- The side at load ----------------------------------------------------------

// The side aot_team_start asks for: RED or BLU, or 0 for random.
int GetAotStartSide()
{
    char start[16];
    g_CvarAotTeamStart.GetString(start, sizeof(start));
    if (StrEqual(start, "red", false))
    {
        return view_as<int>(TFTeam_Red);
    }
    if (StrEqual(start, "blu", false) || StrEqual(start, "blue", false))
    {
        return view_as<int>(TFTeam_Blue);
    }
    if (!StrEqual(start, "random", false))
    {
        LogError("AOT: aot_team_start \"%s\" is not random, red or blu; picking at random", start);
    }
    return 0;
}

// At OnMapInit, before the configs of the new map: the mode and side as the
// cvars and the last switch left them. True when the map loads for humans on
// BLU: reversed, or for BLU to attack (aot_blu_role, blu_attack.inc).
bool WantsAotBluLoad()
{
    if (!CanAotLoadBlu())
    {
        g_AotNextSide = 0;
    }
    int side = GetAotSettledSide();
    if (side == 0)
    {
        side = GetRandomInt(0, 1) == 0 ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
    }
    return side == view_as<int>(TFTeam_Blue);
}

// Humans on BLU need team mode and the BLU guard.
bool CanAotLoadBlu()
{
    char value[16];
    g_CvarAotMode.GetString(value, sizeof(value));
    return ParseAotMode(value) == AOT_MODE_TEAM && IsAotBotAttributesGuarded();
}

// The side a load is for by the last switch and the cvars, or 0 when either
// will do (aot_team_start random).
int GetAotSettledSide()
{
    if (!CanAotLoadBlu())
    {
        return view_as<int>(TFTeam_Red);
    }
    return g_AotNextSide != 0 ? g_AotNextSide : GetAotStartSide();
}

// The map can load reversed: AOT runs on it this load, and it is not an mvm_
// map (made for robots on BLU).
bool IsAotMapSwappable()
{
    return g_AotPlanned && !IsAotMvmMap();
}

// The humans' side needs the map loaded the other way, unless the switch can
// be made live (side_live.inc, asked first): the robot spawns are placed, and
// the teams swapped, while the map loads. So does BLU in the
// other aot_blu_role: the server's first map loads before aot.cfg sets it.
bool AotSideNeedsReload(int side)
{
    if (!IsAotMapSwappable())
    {
        return false;
    }
    bool blu = side == view_as<int>(TFTeam_Blue);
    return blu != IsAotLoadedBlu() || (blu && IsAotBluAttack() != WantsAotBluAttack());
}

// The reload that waits its 5 seconds; null when none does.
Handle g_AotSideReload;
// The mission the map runs on after that reload, and the map; "" for none.
char g_AotKeptMission[AOT_MAX_MISSION];
char g_AotKeptMap[PLATFORM_MAX_PATH];

// Loads the map again with the humans on side.
void ReloadAotMapForSide(int side, const char[] why)
{
    if (g_AotNextSide == side)
    {
        return;
    }
    g_AotNextSide = side;
    char name[8];
    GetAotSideName(side, name, sizeof(name));
    LogMessage("AOT: %s loads again with the humans on %s (%s)", g_AotMap, name, why);
    AotTrace("side_reload", "side=%d why=%s", side, why);
    AotChatAll("Humans switch to %s: the map loads again in 5 seconds, and the mission starts from wave 1.", name);
    g_AotSideReload = CreateTimer(5.0, Timer_AotReloadMap, _, TIMER_FLAG_NO_MAPCHANGE);
}

// An admin takes the switch back before the map loads again.
void CancelAotSideReload()
{
    if (g_AotSideReload != null)
    {
        delete g_AotSideReload;
        g_AotNextSide = 0;
    }
}

// The map ends: a reload that still waited is off (its timer ends with the
// map), and its side is not for the next map.
void ForgetAotSideReload()
{
    if (g_AotSideReload != null)
    {
        g_AotSideReload = null;
        g_AotNextSide = 0;
    }
}

// The mission the map ran, or was voted to run, before a switch of side loaded
// it again. Once, and only for that map.
bool TakeAotKeptMission(const char[] mapName, char[] mission, int maxlen)
{
    bool kept = g_AotKeptMission[0] != '\0' && StrEqual(g_AotKeptMap, mapName, false);
    if (kept)
    {
        strcopy(mission, maxlen, g_AotKeptMission);
    }
    g_AotKeptMission[0] = '\0';
    return kept;
}

public Action Timer_AotReloadMap(Handle timer)
{
    g_AotSideReload = null;
    strcopy(g_AotKeptMission, sizeof(g_AotKeptMission), g_AotPlanned ? g_AotPopfile : "");
    strcopy(g_AotKeptMap, sizeof(g_AotKeptMap), g_AotMap);
    char raw[PLATFORM_MAX_PATH];
    GetCurrentMap(raw, sizeof(raw));
    ForceChangeLevel(raw, "AOT: the humans switch sides");
    return Plugin_Stop;
}

// ---- The swap -------------------------------------------------------------------

#define AOT_SWAP_VALUE 1024

// Called at the end of AOT's edits of a loading map (map_load.inc).
void SwapAotMapTeams(const char[] mapName)
{
    int count = EntityLump.Length();
    int changed;
    int scripts;
    char classname[64];
    char key[64];
    char value[AOT_SWAP_VALUE];
    for (int index = 0; index < count; index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        if (StrEqual(classname, "logic_script", false))
        {
            scripts++;
        }
        int keys = entry.Length;
        for (int slot = 0; slot < keys; slot++)
        {
            entry.Get(slot, key, sizeof(key), value, sizeof(value));
            if (StrEqual(key, "vscripts", false) && value[0] != '\0')
            {
                scripts++;
            }
            // A value too long for the buffer is left as it is.
            if (strlen(value) >= sizeof(value) - 1)
            {
                continue;
            }
            bool keyChanged = SwapAotTeamKey(classname, key, sizeof(key));
            bool valueChanged = SwapAotTeamValue(key, value, sizeof(value));
            if (keyChanged || valueChanged)
            {
                entry.Update(slot, key, value);
                changed++;
            }
        }
        delete entry;
    }
    LogMessage("AOT: %s loads reversed: robots on RED, humans on BLU (%d team settings swapped)", mapName, changed);
    if (scripts > 0)
    {
        LogMessage("AOT: %s runs VScript (%d entities); a script's own team checks are not swapped", mapName, scripts);
    }
}

// The 2 or 3 at text[at], swapped. False when there is none.
bool SwapAotTeamDigit(char[] text, int at)
{
    if (text[at] == '2')
    {
        text[at] = '3';
        return true;
    }
    if (text[at] == '3')
    {
        text[at] = '2';
        return true;
    }
    return false;
}

// A key named for a team, renamed for the other one.
bool SwapAotTeamKey(const char[] classname, char[] key, int maxlen)
{
    int length = strlen(key);
    // Outputs: OnCapTeam1, OnWonByTeam2, OnStartTeam1, OnOwnerChangedToTeam2.
    if (length > 6 && StrContains(key, "On", false) == 0 && StrContains(key[length - 5], "Team", false) == 0)
    {
        if (key[length - 1] == '1' || key[length - 1] == '2')
        {
            key[length - 1] = key[length - 1] == '1' ? '2' : '1';
            return true;
        }
    }
    if (StrEqual(key, "round_redspawn", false))
    {
        strcopy(key, maxlen, "round_bluespawn");
        return true;
    }
    if (StrEqual(key, "round_bluespawn", false))
    {
        strcopy(key, maxlen, "round_redspawn");
        return true;
    }
    // team_cancap_2, team_icon_3, team_base_icon_2, team_previouspoint_3_0.
    bool points = StrContains(classname, "team_control_point", false) == 0 || StrEqual(classname, "trigger_capture_area", false);
    if (!points || StrContains(key, "team_", false) != 0)
    {
        return false;
    }
    for (int at = 5; at < length - 1; at++)
    {
        if (key[at] == '_' && (key[at + 1] == '2' || key[at + 1] == '3') && (key[at + 2] == '\0' || key[at + 2] == '_'))
        {
            return SwapAotTeamDigit(key, at + 1);
        }
    }
    return false;
}

// A value that is a team, or an output that names one.
bool SwapAotTeamValue(const char[] key, char[] value, int maxlen)
{
    if (StrEqual(key, "TeamNum", false) || StrEqual(key, "team", false) || StrEqual(key, "point_default_owner", false)
        || StrEqual(key, "display_to_team", false) || StrEqual(key, "cpm_restrict_team_cap_win", false)
        || StrEqual(key, "cpr_restrict_team_cap_win", false))
    {
        return value[1] == '\0' && SwapAotTeamDigit(value, 0);
    }
    return SwapAotOutput(value, maxlen);
}

// An output: target, input, parameter, delay and times, split by commas or,
// in newer maps, by ESC characters.
bool SwapAotOutput(char[] value, int maxlen)
{
    int separator = FindCharInString(value, 27) != -1 ? 27 : ',';
    int first = FindCharInString(value, separator);
    if (first == -1)
    {
        return false;
    }
    int second = FindCharInString(value[first + 1], separator);
    if (second == -1)
    {
        return false;
    }
    second += first + 1;
    char input[96];
    int inputLength = second - first;
    strcopy(input, inputLength < sizeof(input) ? inputLength : sizeof(input), value[first + 1]);
    bool changed = SwapAotTeamInput(input, sizeof(input));
    // The parameter of an input that takes a team.
    if (StrEqual(input, "SetTeam", false) || StrEqual(input, "SetOwner", false) || StrEqual(input, "SetTeamCanCap", false)
        || StrEqual(input, "SetWinner", false) || StrEqual(input, "SetWinnerAndForceCaps", false))
    {
        int param = second + 1;
        bool single = value[param + 1] == separator || value[param + 1] == ' ' || value[param + 1] == '\0';
        if (single && SwapAotTeamDigit(value, param))
        {
            changed = true;
        }
    }
    if (!changed)
    {
        return false;
    }
    char rest[AOT_SWAP_VALUE];
    strcopy(rest, sizeof(rest), value[second]);
    value[first + 1] = '\0';
    StrCat(value, maxlen, input);
    StrCat(value, maxlen, rest);
    return true;
}

// An input named for a team (tf_gamerules: SetRedTeamRespawnWaveTime,
// SetBlueTeamRole, PlayVORed, SetRedKothClockActive), renamed for the other.
bool SwapAotTeamInput(char[] input, int maxlen)
{
    static const char pairs[][] = {"RedTeam", "BlueTeam", "RedKoth", "BlueKoth", "VORed", "VOBlue"};
    for (int pair = 0; pair < sizeof(pairs); pair += 2)
    {
        if (StrContains(input, pairs[pair], false) != -1)
        {
            ReplaceString(input, maxlen, pairs[pair], pairs[pair + 1], false);
            return true;
        }
        if (StrContains(input, pairs[pair + 1], false) != -1)
        {
            ReplaceString(input, maxlen, pairs[pair + 1], pairs[pair], false);
            return true;
        }
    }
    return false;
}
