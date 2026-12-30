// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_ATTACK_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_ATTACK_INCLUDED

// The AOT host check with the humans attacking as BLU (aot_blu_role attack,
// AOT's blu_attack.inc). The robots play RED and defend, so wave 1 is played
// the other way round (play.inc):
//  1. Watch: the robots alone for ATTACK_WATCH seconds. They leave RED's
//     spawn for BLU's objective; a capture of theirs is counted as before.
//  2. Objective: the stand-in completes BLU's objective, up to
//     ATTACK_OBJECTIVE seconds, until TF2 says the wave is complete:
//       - control points and payload: it takes RED's base point, the one the
//         HUD marks as RED's (SetOwner, as the payload's last checkpoint does).
//         On a cp_ map where RED has none it takes every point (cp_cloak),
//         and in a cart race the point at the end of BLU's own track;
//       - King of the Hill: it takes the hill and RED may no longer capture
//         it, so BLU's clock runs out (ATTACK_HILL_CLOCK at most);
//       - CTF: it picks up RED's intel and brings it to BLU's capture zone,
//         where it deploys it as a human does. On a map where each team
//         carries its own flag to the enemy's gate (ctf_crasher), it takes
//         BLU's flag to BLU's zone;
//       - Special Delivery: the same with the Australium, in the map's zone;
//       - Player and Robot Destruction, PASS Time: BLU's score goes to the
//         win score;
//       - Arena: it takes the point.
//     A mode without an objective for BLU (Versus Saxton Hale, Zombie
//     Infection) is won by killing the robots, after ATTACK_KILL seconds.
//     AOT must then win the wave for BLU and move the mission to wave 2.
//  3. Wave 2, as before.
// The PLAY line adds attack=<0|1> did=<what the stand-in did> attack_won=<0|1:
// AOT's aot_attack_won trace> next=<the wave AOT moved to; 0 after the last>.
// Included from aot_host_check.sp.

#define ATTACK_WATCH 30
#define ATTACK_OBJECTIVE 270
// Without an objective, or with one that has not won the wave (a hill takes
// 180 seconds), the robots die.
#define ATTACK_KILL 45
#define ATTACK_KILL_LATE 230
// The stand-in walks into BLU's zone again this long after the last time, if
// it still has the intel (a deploy takes about 4 seconds).
#define ATTACK_ZONE_AGAIN 12.0
// BLU's hill clock is set to this when it is longer (420 seconds on
// koth_lakeside_event): AOT has to see it run out within ATTACK_OBJECTIVE.
#define ATTACK_HILL_CLOCK 180

char g_AttackDid[8];
bool g_AttackWon;
int g_AttackNext = -1;
float g_AttackZoneAt;

void ResetAttack()
{
    strcopy(g_AttackDid, sizeof(g_AttackDid), "none");
    g_AttackWon = false;
    g_AttackNext = -1;
    g_AttackZoneAt = -1000.0;
}

// The humans are on BLU and attack.
bool IsAttackMode()
{
    ConVar role = FindConVar("aot_blu_role");
    if (role == null || HumanSide() != view_as<int>(TFTeam_Blue))
    {
        return false;
    }
    char value[16];
    role.GetString(value, sizeof(value));
    return StrEqual(value, "attack", false);
}

// The side that owns the map's defences: RED when BLU's humans attack, else
// the humans'.
int DefendSide()
{
    return IsAttackMode() ? view_as<int>(TFTeam_Red) : HumanSide();
}

void AttackSawTrace(const char[] kind, const char[] detail)
{
    if (!StrEqual(kind, "aot_attack_won") || StrContains(detail, "result=ignored") != -1)
    {
        return;
    }
    g_AttackWon = true;
    int at = StrContains(detail, "next=");
    g_AttackNext = at != -1 ? StringToInt(detail[at + 5]) : -1;
}

// One second of the objective step.
void AttackTick(int standIn)
{
    if (standIn <= 0 || GameRules_GetRoundState() != RoundState_RoundRunning)
    {
        return;
    }
    if (!IsPlayerAlive(standIn))
    {
        TF2_RespawnPlayer(standIn);
        return;
    }
    if (GameRules_GetProp("m_bPlayingKoth"))
    {
        TakeAttackHill(standIn);
    }
    else if (!TakeAttackArena(standIn) && !TakeAttackScore() && !CarryAttackAustralium(standIn) && !TakeAttackBasePoint(standIn))
    {
        CarryAttackIntel(standIn);
    }
}

void AttackOrKill(int standIn, int ticks)
{
    if (ticks >= ATTACK_KILL_LATE || (ticks >= ATTACK_KILL && StrEqual(g_AttackDid, "none")))
    {
        if (GameRules_GetRoundState() == RoundState_RoundRunning)
        {
            KillRobots(standIn);
        }
        return;
    }
    AttackTick(standIn);
}

// The modes a score wins. cp_carrier's script makes a player destruction logic
// (no Hammer number) for its boss bar only: its points win.
bool TakeAttackScore()
{
    static const char logics[][] = {"tf_logic_player_destruction", "tf_logic_robot_destruction"};
    for (int i = 0; i < sizeof(logics); i++)
    {
        int logic = FindEntityByClassname(-1, logics[i]);
        if (logic != -1 && GetEntProp(logic, Prop_Data, "m_iHammerID") == 0 && FindEntityByClassname(-1, "team_control_point") != -1)
        {
            continue;
        }
        int win = logic != -1 ? GetEntProp(logic, Prop_Send, "m_nMaxPoints") : 0;
        if (win > 0)
        {
            SetEntProp(logic, Prop_Send, "m_nBlueScore", win);
            SetEntProp(logic, Prop_Send, "m_nBlueTargetPoints", win);
            strcopy(g_AttackDid, sizeof(g_AttackDid), "score");
            return true;
        }
    }
    ConVar goals = FindConVar("tf_passtime_scores_per_round");
    if (goals == null || goals.IntValue <= 0 || FindEntityByClassname(-1, "passtime_logic") == -1)
    {
        return false;
    }
    int team = -1;
    while ((team = FindEntityByClassname(team, "tf_team")) != -1)
    {
        if (GetEntProp(team, Prop_Send, "m_iTeamNum") == view_as<int>(TFTeam_Blue))
        {
            SetEntProp(team, Prop_Send, "m_nFlagCaptures", goals.IntValue);
            strcopy(g_AttackDid, sizeof(g_AttackDid), "score");
        }
    }
    return true;
}

bool TakeAttackArena(int standIn)
{
    // arena_afterlife's script plays Arena without the logic, and makes a
    // player destruction logic for its HUD only.
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    int point = FindEntityByClassname(-1, "team_control_point");
    if (point == -1 || (FindEntityByClassname(-1, "tf_logic_arena") == -1 && strncmp(map, "arena_", 6, false) != 0))
    {
        return false;
    }
    SetAttackPointBlu(point, standIn, "arena");
    return true;
}

// Special Delivery: the Australium picked up, then its zone switched on and
// the stand-in put in it. The lift that opens the zone takes most of a minute.
bool CarryAttackAustralium(int standIn)
{
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1 && GetEntProp(flag, Prop_Send, "m_nType") != 4)
    {
    }
    int zone = FindEntityByClassname(-1, "func_capturezone");
    if (flag == -1 || zone == -1)
    {
        return false;
    }
    float at[3];
    if (GetEntPropEnt(standIn, Prop_Send, "m_hItem") != flag)
    {
        GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", at);
        at[2] += 8.0;
        TeleportEntity(standIn, at, NULL_VECTOR, view_as<float>({0.0, 0.0, 0.0}));
        return true;
    }
    strcopy(g_AttackDid, sizeof(g_AttackDid), "sd");
    AcceptEntityInput(zone, "Enable");
    PutInAttackZone(standIn, zone);
    return true;
}

// On the floor in the middle of a capture zone.
void PutInAttackZone(int standIn, int zone)
{
    float at[3];
    float mins[3];
    float maxs[3];
    GetEntPropVector(zone, Prop_Data, "m_vecAbsOrigin", at);
    GetEntPropVector(zone, Prop_Data, "m_vecMins", mins);
    GetEntPropVector(zone, Prop_Data, "m_vecMaxs", maxs);
    at[0] += (mins[0] + maxs[0]) * 0.5;
    at[1] += (mins[1] + maxs[1]) * 0.5;
    at[2] += mins[2] + 8.0;
    TeleportEntity(standIn, at, NULL_VECTOR, view_as<float>({0.0, 0.0, 0.0}));
}

void SetAttackPointBlu(int point, int standIn, const char[] did)
{
    if (GetEntProp(point, Prop_Send, "m_iTeamNum") != view_as<int>(TFTeam_Blue))
    {
        SetVariantInt(view_as<int>(TFTeam_Blue));
        AcceptEntityInput(point, "SetOwner", standIn, standIn);
        strcopy(g_AttackDid, sizeof(g_AttackDid), did);
    }
}

// The name of the last point on a cart's track; false when it has none.
bool GetTrackEnd(int watcher, char[] name, int maxlen)
{
    char field[32];
    // TF2's MAX_CONTROL_POINTS links.
    for (int link = 7; link >= 0; link--)
    {
        FormatEx(field, sizeof(field), "m_iszLinkedCPs[%d]", link);
        if (!HasEntProp(watcher, Prop_Data, field))
        {
            continue;
        }
        GetEntPropString(watcher, Prop_Data, field, name, maxlen);
        if (name[0] != '\0')
        {
            return true;
        }
    }
    return false;
}

// The point ends the track of a cart of this team: taking it decides the wave
// in a cart race.
bool IsTrackEndOf(int point, int team)
{
    char name[64];
    char end[64];
    GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (GetEntProp(watcher, Prop_Send, "m_iTeamNum") == team && GetTrackEnd(watcher, end, sizeof(end)) && StrEqual(name, end, false))
        {
            return true;
        }
    }
    return false;
}

// The point at the end of the track of BLU's cart that is on now, by its name;
// false on a map where BLU has no cart of its own.
bool FindAttackTrackEnd(char[] name, int maxlen)
{
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (GetEntProp(watcher, Prop_Data, "m_bDisabled") || GetEntProp(watcher, Prop_Send, "m_iTeamNum") != view_as<int>(TFTeam_Blue))
        {
            continue;
        }
        if (GetTrackEnd(watcher, name, maxlen))
        {
            return true;
        }
    }
    return false;
}

// RED's base point, taken. Where RED has none, as every point starts neutral:
// every point of a cp_ map, and the end of BLU's track in a cart race. False
// when there is nothing to take.
bool TakeAttackBasePoint(int standIn)
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (resource == -1)
    {
        return false;
    }
    int index = GetEntProp(resource, Prop_Send, "m_iBaseControlPoints", _, view_as<int>(TFTeam_Red));
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    bool every = index < 0 && strncmp(map, "cp_", 3, false) == 0;
    char end[64];
    bool race = index < 0 && strncmp(map, "plr_", 4, false) == 0 && FindAttackTrackEnd(end, sizeof(end));
    char name[64];
    bool taken = false;
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
        if (every || (race && StrEqual(name, end, false)) || (index >= 0 && GetEntProp(point, Prop_Data, "m_iPointIndex") == index))
        {
            SetAttackPointBlu(point, standIn, CountCartWatchers(true) > 0 ? "cart" : "point");
            taken = true;
        }
    }
    return taken;
}

// Every hill: BLU's clock runs only while it holds them all (2koth_abbey).
// RED is kept off each second: koth_synthetic_event's boss lets it capture again.
void TakeAttackHill(int standIn)
{
    char areaPoint[64];
    int area = -1;
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
    {
        GetEntPropString(area, Prop_Data, "m_iszCapPointName", areaPoint, sizeof(areaPoint));
        if (areaPoint[0] != '\0')
        {
            SetVariantString("2 0");
            AcceptEntityInput(area, "SetTeamCanCap");
        }
    }
    int clock = GameRules_GetPropEnt("m_hBlueKothTimer");
    if (clock > MaxClients && IsValidEntity(clock) && !GetEntProp(clock, Prop_Send, "m_bTimerPaused") && !GetEntProp(clock, Prop_Send, "m_bIsDisabled")
        && GetEntPropFloat(clock, Prop_Send, "m_flTimerEndTime") - GetGameTime() > float(ATTACK_HILL_CLOCK))
    {
        SetVariantInt(ATTACK_HILL_CLOCK);
        AcceptEntityInput(clock, "SetTime");
    }
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        SetAttackPointBlu(point, standIn, "koth");
    }
}

// RED's intel picked up, then brought to where BLU's own intel stands, in
// BLU's capture zone.
void CarryAttackIntel(int standIn)
{
    int red = -1;
    int blu = -1;
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        if (GetEntProp(flag, Prop_Send, "m_nType") != 0)
        {
            continue;
        }
        int team = GetEntProp(flag, Prop_Send, "m_iTeamNum");
        red = team == view_as<int>(TFTeam_Red) && !GetEntProp(flag, Prop_Send, "m_bDisabled") ? flag : red;
        blu = team == view_as<int>(TFTeam_Blue) ? flag : blu;
    }
    if (red == -1)
    {
        CarryAttackOwnFlag(standIn);
        return;
    }
    float at[3];
    if (GetEntPropEnt(standIn, Prop_Send, "m_hItem") != red)
    {
        GetEntPropVector(red, Prop_Data, "m_vecAbsOrigin", at);
        at[2] += 8.0;
        TeleportEntity(standIn, at, NULL_VECTOR, view_as<float>({0.0, 0.0, 0.0}));
        return;
    }
    strcopy(g_AttackDid, sizeof(g_AttackDid), "flag");
    if (blu == -1 || GetGameTime() - g_AttackZoneAt < ATTACK_ZONE_AGAIN)
    {
        return;
    }
    g_AttackZoneAt = GetGameTime();
    GetEntPropVector(blu, Prop_Data, "m_vecAbsOrigin", at);
    at[2] += 8.0;
    TeleportEntity(standIn, at, NULL_VECTOR, view_as<float>({0.0, 0.0, 0.0}));
}

// TF2's invade flag: BLU's own flag picked up, then brought to BLU's capture
// zone at RED's gate.
void CarryAttackOwnFlag(int standIn)
{
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1
        && (GetEntProp(flag, Prop_Send, "m_nType") != 3 || GetEntProp(flag, Prop_Send, "m_iTeamNum") != view_as<int>(TFTeam_Blue) || GetEntProp(flag, Prop_Send, "m_bDisabled")))
    {
    }
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1
        && (GetEntProp(zone, Prop_Send, "m_iTeamNum") != view_as<int>(TFTeam_Blue) || GetEntProp(zone, Prop_Send, "m_bDisabled")))
    {
    }
    if (flag == -1 || zone == -1)
    {
        return;
    }
    if (GetEntPropEnt(standIn, Prop_Send, "m_hItem") != flag)
    {
        float at[3];
        GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", at);
        at[2] += 8.0;
        TeleportEntity(standIn, at, NULL_VECTOR, view_as<float>({0.0, 0.0, 0.0}));
        return;
    }
    strcopy(g_AttackDid, sizeof(g_AttackDid), "flag");
    if (GetGameTime() - g_AttackZoneAt < ATTACK_ZONE_AGAIN)
    {
        return;
    }
    g_AttackZoneAt = GetGameTime();
    PutInAttackZone(standIn, zone);
}
