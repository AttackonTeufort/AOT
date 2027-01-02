// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_PD_ZONE_OLD_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_PD_ZONE_OLD_INCLUDED

// Player Destruction (#71) with aot_pd_rd_scoring 0: the capture zones as in
// AOT 1.5.10, in place of goal_pd_zone.inc's.
//   - every zone is the robots' side's: TF2's robot carrying a flag walks to
//     its own team's zone (CTFBot::GetFlagCaptureZone), and a pd_ zone belongs
//     to no team;
//   - for the one touch of an open zone by a carrier of the attacking side the
//     Mann vs. Machine mode is off, as for a BLU human's deploy
//     (bomb_capture.inc). A carrier's flag event is no captured bomb, so it is
//     not passed on.
// This goes when goal_pd_zone.inc is proven on every pd_ map.
// Included from aot.sp, before goal_pd.inc.

// Capture zones whose touch is hooked, as entity references.
int g_AotPdOldZones[AOT_PD_MAX_ZONES] = {INVALID_ENT_REFERENCE, ...};
// The carrier whose zone touch runs with Mann vs. Machine off right now.
int g_AotPdOldBanker = -1;
bool g_AotPdOldEventHooked;

bool IsAotPdOldZoneOpen(int zone, int team)
{
    int zoneTeam = GetEntProp(zone, Prop_Send, "m_iTeamNum");
    return !GetEntProp(zone, Prop_Data, "m_bDisabled") && (zoneTeam == 0 || zoneTeam == team);
}

// The open zone nearest to a carrier of the team (else to a robot), on the
// floor, or -1.
int FindAotPdOldOpenZone(int team, float origin[3])
{
    int best = -1;
    float bestGap = -1.0;
    float center[3];
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        if (!IsAotPdOldZoneOpen(zone, team))
        {
            continue;
        }
        GetAotEntityCenter(zone, center);
        float gap = GetAotPdCarrierGap(team, center);
        if (gap < 0.0)
        {
            gap = GetAotPdRobotGap(center, true);
        }
        if (best == -1 || (gap >= 0.0 && (bestGap < 0.0 || gap < bestGap)))
        {
            best = zone;
            bestGap = gap;
            origin = center;
        }
    }
    if (best != -1)
    {
        DropAotGoalToGround(origin);
    }
    return best;
}

// Every zone becomes the attacking side's, and its touch is hooked once.
void KeepAotPdOldZones()
{
    int side = GetAotAttackSide();
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        int team = GetEntProp(zone, Prop_Send, "m_iTeamNum");
        if (team != side)
        {
            SetEntProp(zone, Prop_Send, "m_iTeamNum", side);
            AotTrace("aot_pd_zone", "zone=%d team=%d now=%d open=%d", zone, team, side, !GetEntProp(zone, Prop_Data, "m_bDisabled"));
        }
        HookAotPdOldZone(zone);
    }
}

void HookAotPdOldZone(int zone)
{
    int ref = AotEntRef(zone);
    int slot = -1;
    for (int index = 0; index < AOT_PD_MAX_ZONES; index++)
    {
        if (g_AotPdOldZones[index] == ref)
        {
            return;
        }
        if (slot == -1 && EntRefToEntIndex(g_AotPdOldZones[index]) == INVALID_ENT_REFERENCE)
        {
            slot = index;
        }
    }
    if (slot == -1)
    {
        return;
    }
    g_AotPdOldZones[slot] = ref;
    SDKHook(zone, SDKHook_Touch, OnAotPdOldZoneTouch);
    SDKHook(zone, SDKHook_TouchPost, OnAotPdOldZoneTouchPost);
}

// Before the zone's own touch: a carrier of the attacking side in an open zone
// during a wave banks, with Mann vs. Machine off for this touch.
public Action OnAotPdOldZoneTouch(int zone, int other)
{
    if (!IsAotClient(other) || g_AotPdOldBanker != -1 || !g_AotRuntime || GetClientTeam(other) != GetAotAttackSide()
        || GetAotPdCarried(other) == -1 || !IsAotPdOldZoneOpen(zone, GetAotAttackSide()) || !IsAotWaveRunning())
    {
        return Plugin_Continue;
    }
    g_AotPdOldBanker = other;
    GameRules_SetProp("m_bPlayingMannVsMachine", 0);
    return Plugin_Continue;
}

public void OnAotPdOldZoneTouchPost(int zone, int other)
{
    if (g_AotPdOldBanker != -1 && other == g_AotPdOldBanker)
    {
        GuardAotPdOldMode();
    }
}

// The mode is never left off past a touch.
void GuardAotPdOldMode()
{
    if (g_AotPdOldBanker != -1)
    {
        g_AotPdOldBanker = -1;
        GameRules_SetProp("m_bPlayingMannVsMachine", 1);
    }
}

// A banked point is no flag capture: outcome.inc would read it as a deployed
// bomb and lose the wave at the first point.
public Action OnAotPdOldFlagEvent(Event event, const char[] name, bool dontBroadcast)
{
    if (event.GetInt("eventtype") != AOT_FLAGEVENT_CAPTURE || GetAotMapMode() != AOT_MAPMODE_PD || UseAotPdScoring())
    {
        return Plugin_Continue;
    }
    int client = event.GetInt("player");
    if (!IsAotClient(client) || GetAotPdCarried(client) == -1)
    {
        return Plugin_Continue;
    }
    AotTrace("aot_pd_bank_event", "client=%d banking=%d", client, g_AotPdOldBanker == client);
    return Plugin_Handled;
}

// Every AOT tick, before the scores are read.
void TickAotPdOldZones()
{
    if (!g_AotPdOldEventHooked)
    {
        g_AotPdOldEventHooked = true;
        HookEvent("teamplay_flag_event", OnAotPdOldFlagEvent, EventHookMode_Pre);
    }
    KeepAotPdOldZones();
}

int CountAotPdOldOpenZones(int team)
{
    int open;
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        if (IsAotPdOldZoneOpen(zone, team))
        {
            open++;
        }
    }
    return open;
}

// Map end: forget the zones.
void ResetAotPdOldZones()
{
    GuardAotPdOldMode();
    for (int index = 0; index < AOT_PD_MAX_ZONES; index++)
    {
        g_AotPdOldZones[index] = INVALID_ENT_REFERENCE;
    }
}
