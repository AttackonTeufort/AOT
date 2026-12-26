// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_CP_RULES_INCLUDED
    #endinput
#endif
#define _AOT_CP_RULES_INCLUDED

// AOT: the control points the humans take are earned, not run over (#79). On
// a control point map AOT turned into Mann vs. Machine (five points,
// attack/defend, territorial control; not King of the Hill, payload or a mode
// with its own goal), during a wave:
//   - slower captures (cp_capture.inc): the humans' capture time is the map's
//     times aot_cp_cap_time, plus aot_cp_cap_time_player for each human past
//     the first and aot_cp_cap_time_modded on a x10 or x1000 server, at most
//     aot_cp_cap_time_max. Only the first aot_cp_cappers humans on a point
//     speed its capture up, and a Scout counts as one (aot_cp_scout_double).
//     Humans who attack on an attack/defend map are on the clock, so there it
//     is aot_cp_ad_cap_time times the map's own and nothing more, all of
//     aot_cp_ad_cappers count, and it falls back at aot_cp_ad_decay (#102);
//   - the gate (cp_gate.inc), off by default (#96: aot_cp_gate_share_max 0).
//     On, the points the humans may take next stay shut until they destroyed
//     a share of the wave's robots: aot_cp_gate_share in wave 1,
//     aot_cp_gate_share_wave more in each later wave, at most
//     aot_cp_gate_share_max, and never more robots than the wave has left. It
//     shuts again after each point the humans take. A shut point shows TF2's
//     lock on the HUD where the robots hold it, and chat and a hint on the
//     point say how many robots are left to destroy;
//   - a capture nobody stands on falls back in aot_cp_decay seconds (TF2's
//     mp_capdeteriorate_time, for the map; the map's own value comes back at
//     the map's end);
//   - the robots: some of them hold the humans' next point, or go back for a
//     point they lost (robot_spread.inc). A robot on a point blocks the
//     humans' capture, as in TF2.
// Whichever side the humans play: attacking as BLU they take the map's
// points; defending they take back the points the robots took. All of it is
// rules on entities and cvars of the map, nothing on the players' clients.
// Every number is a cvar, read live. aot_cp_rules 0 turns it all off.
// Included from aot.sp, after robot_spread.inc.

#define AOT_CP_TICK 0.25
// Capture areas AOT changes at once, over all points.
#define AOT_CP_MAX_AREAS 16

ConVar g_CvarAotCpRules;
ConVar g_CvarAotCpGateShare;
ConVar g_CvarAotCpGateWave;
ConVar g_CvarAotCpGateMax;
ConVar g_CvarAotCpCapTime;
ConVar g_CvarAotCpCapTimePlayer;
ConVar g_CvarAotCpCapTimeModded;
ConVar g_CvarAotCpCapTimeMax;
ConVar g_CvarAotCpCappers;
ConVar g_CvarAotCpScoutDouble;
ConVar g_CvarAotCpDecay;
ConVar g_CvarAotCpAdCapTime;
ConVar g_CvarAotCpAdCappers;
ConVar g_CvarAotCpAdDecay;

#include "cp_gate.inc"
#include "cp_capture.inc"

// From OnPluginStart (aot.sp).
void InitAotCpRules()
{
    g_CvarAotCpRules = CreateConVar("aot_cp_rules", "1", "Control point maps: the humans' captures are slower and fall back fast, and some robots hold the humans' next point", _, true, 0.0, true, 1.0);
    g_CvarAotCpGateShare = CreateConVar("aot_cp_gate_share", "0.4", "Share of the wave's robots the humans destroy in wave 1 before their next control point opens, while aot_cp_gate_share_max is above 0", _, true, 0.0, true, 1.0);
    g_CvarAotCpGateWave = CreateConVar("aot_cp_gate_share_wave", "0.025", "Added to aot_cp_gate_share for each wave after the first", _, true, 0.0, true, 1.0);
    g_CvarAotCpGateMax = CreateConVar("aot_cp_gate_share_max", "0", "The most aot_cp_gate_share grows to (0: no gate, points are never locked behind a robot count)", _, true, 0.0, true, 1.0);
    g_CvarAotCpCapTime = CreateConVar("aot_cp_cap_time", "4.0", "The humans' capture time on control point maps, times the map's own", _, true, 1.0, true, 10.0);
    g_CvarAotCpCapTimePlayer = CreateConVar("aot_cp_cap_time_player", "0.05", "Added to aot_cp_cap_time for each human on the team past the first", _, true, 0.0, true, 1.0);
    g_CvarAotCpCapTimeModded = CreateConVar("aot_cp_cap_time_modded", "0.5", "Added to aot_cp_cap_time on a x10 or x1000 server", _, true, 0.0, true, 5.0);
    g_CvarAotCpCapTimeMax = CreateConVar("aot_cp_cap_time_max", "6.0", "The most the humans' capture time grows to, times the map's own", _, true, 1.0, true, 10.0);
    g_CvarAotCpCappers = CreateConVar("aot_cp_cappers", "2", "Humans on a point who speed its capture up (0: all of them)", _, true, 0.0, true, 32.0);
    g_CvarAotCpScoutDouble = CreateConVar("aot_cp_scout_double", "0", "A Scout captures as two players on control point maps", _, true, 0.0, true, 1.0);
    g_CvarAotCpDecay = CreateConVar("aot_cp_decay", "12.0", "Seconds a capture nobody stands on takes to fall back on control point maps (mp_capdeteriorate_time; 0: the map's own)", _, true, 0.0, true, 300.0);
    g_CvarAotCpAdCapTime = CreateConVar("aot_cp_ad_cap_time", "2.0", "Attack/defend maps, the humans attacking: their capture time, times the map's own, in place of aot_cp_cap_time and all that is added to it", _, true, 1.0, true, 10.0);
    g_CvarAotCpAdCappers = CreateConVar("aot_cp_ad_cappers", "0", "Attack/defend maps, the humans attacking: humans on a point who speed its capture up (0: all of them)", _, true, 0.0, true, 32.0);
    g_CvarAotCpAdDecay = CreateConVar("aot_cp_ad_decay", "0", "Attack/defend maps, the humans attacking: seconds a capture nobody stands on takes to fall back (0: the map's own)", _, true, 0.0, true, 300.0);
    HookEvent("mvm_begin_wave", OnAotCpWaveBegin, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", OnAotCpWaveOver, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", OnAotCpWaveOver, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_start", OnAotCpWaveOver, EventHookMode_PostNoCopy);
    HookEvent("teamplay_point_captured", OnAotCpCaptured);
    HookEvent("player_death", OnAotCpDeath);
    HookEvent("player_spawn", OnAotCpSpawn);
    CreateTimer(AOT_CP_TICK, Timer_AotCpRules, _, TIMER_REPEAT);
}

// A map these rules are for: a normal control point map AOT runs.
bool IsAotCpRulesMap()
{
    if (g_CvarAotCpRules == null || !g_CvarAotCpRules.BoolValue || !g_AotRuntime || !AreAotMapRulesWanted())
    {
        return false;
    }
    int mode = GetAotMapMode();
    if (mode != AOT_MAPMODE_CP && mode != AOT_MAPMODE_AD && mode != AOT_MAPMODE_TC)
    {
        return false;
    }
    if (GetAotMapVariants() & (AOT_MAPVARIANT_VSH | AOT_MAPVARIANT_ZI))
    {
        return false;
    }
    return !IsAotCartRound() && GetAotObjectiveResource() != -1;
}

// The humans attack on an attack/defend map: they race the map's clock, and
// the aot_cp_ad_ settings hold in place of the others.
bool IsAotCpAttackDefend()
{
    return IsAotBluAttack() && GetAotMapMode() == AOT_MAPMODE_AD;
}

// The rules apply now: such a map, in a wave.
bool AreAotCpRulesWanted()
{
    return IsAotCpRulesMap() && IsAotWaveRunning();
}

// The humans may capture this point now, as TF2 sees it (CanAotTeamTakePoint
// and TF2's TeamMayCapturePoint): AOT's own gate does not count, so a point
// the gate shuts is still the humans' next one.
bool CanAotHumansTakePoint(int resource, int index)
{
    int humans = GetAotTargetTeam();
    if (!CanAotTeamTakePoint(resource, index, humans))
    {
        return false;
    }
    // A point that needs itself first may be taken while locked.
    int base = index * AOT_GOAL_MAX_PREVIOUS + humans * AOT_MAX_POINTS * AOT_GOAL_MAX_PREVIOUS;
    if (GetAotPointArray(resource, "m_iPreviousPoints", base) == index)
    {
        return true;
    }
    return !IsAotPointMapLocked(resource, index);
}

int GetAotCpPointCount(int resource)
{
    int count = resource == -1 ? 0 : GetEntProp(resource, Prop_Send, "m_iNumControlPoints");
    return count > AOT_MAX_POINTS ? AOT_MAX_POINTS : count;
}

// The team_control_point with this index, or -1.
int FindAotCpPoint(int index)
{
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        if (GetEntProp(point, Prop_Data, "m_iPointIndex") == index)
        {
            return point;
        }
    }
    return -1;
}

// The index of the point a capture area belongs to, or -1.
int GetAotCpAreaIndex(int area)
{
    char name[64];
    FindAotAreaPoint(area, name, sizeof(name));
    int point = name[0] != '\0' ? FindAotEntityByName(name, "team_control_point") : -1;
    int index = point != -1 ? GetEntProp(point, Prop_Data, "m_iPointIndex") : -1;
    return index >= 0 && index < AOT_MAX_POINTS ? index : -1;
}

public Action Timer_AotCpRules(Handle timer)
{
    bool map = IsAotCpRulesMap();
    SetAotCpDecay(map);
    if (!map || !IsAotWaveRunning())
    {
        StopAotCpRules();
        return Plugin_Continue;
    }
    int resource = GetAotObjectiveResource();
    TickAotCpGate(resource);
    TickAotCpCapture(resource);
    return Plugin_Continue;
}

// Out of a wave: every point and player as the map has them.
void StopAotCpRules()
{
    ReleaseAotCpGate();
    ReleaseAotCpCapture();
}

// From OnMapEnd (aot.sp): the map's entities go with it; the cvar comes back.
void ResetAotCpRules()
{
    ForgetAotCpGate();
    ForgetAotCpCapture();
    SetAotCpDecay(false);
}

public void OnAotCpWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    g_AotCpWaveKills = 0;
    ShutAotCpGate("wave_start");
}

public void OnAotCpWaveOver(Event event, const char[] name, bool dontBroadcast)
{
    StopAotCpRules();
    g_AotCpNeed = 0;
}

public void OnAotCpCaptured(Event event, const char[] name, bool dontBroadcast)
{
    // Points AOT puts back (map_rules.inc) are no captures.
    if (g_AotResettingPoints || !AreAotCpRulesWanted() || event.GetInt("team") != GetAotTargetTeam())
    {
        return;
    }
    LogMessage("AOT: the humans took control point %d of %s", event.GetInt("cp"), g_AotMap);
    ShutAotCpGate("capture");
}

public void OnAotCpDeath(Event event, const char[] name, bool dontBroadcast)
{
    int victim = GetClientOfUserId(event.GetInt("userid"));
    // TF_DEATHFLAG_DEADRINGER: a Spy's fake death.
    if (!IsAotMissionBot(victim) || GetClientTeam(victim) != GetAotRobotTeam() || (event.GetInt("death_flags") & 32) || !IsAotWaveRunning())
    {
        return;
    }
    g_AotCpKills++;
    g_AotCpWaveKills++;
}

public void OnAotCpSpawn(Event event, const char[] name, bool dontBroadcast)
{
    ForgetAotCpValue(GetClientOfUserId(event.GetInt("userid")));
}
