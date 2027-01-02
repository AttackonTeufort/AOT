// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_SD_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_SD_INCLUDED

// Special Delivery (#71): robots take the neutral Australium and deliver it to
// the rocket's capture zone.
// The official mode: one Australium, an item_teamflag of the Special Delivery
// type and of no team, which either team picks up. A killed carrier drops
// it; it then waits for that team only, and goes home when its return time
// runs out. The map moves the carrier to the capture zone its own way: on
// sd_doomsday a func_flagdetectionzone on the elevator lifts it to the
// rocket while the Australium is on it and lowers it when the Australium is
// gone; at the top the rocket opens and its func_capturezone is switched on.
// Delivering the Australium there wins the round.
// What AOT does here, with the robots attacking:
//   - the marker (objective.inc) goes on the Australium while nobody carries
//     it, so the robots walk over it: in Mann vs. Machine a player of the
//     robots' side picks any flag up by touch (bomb_pickup.inc), and RED
//     picks none up;
//   - while a robot carries it, the marker goes on the way to the rocket (the
//     elevator, or the capture zone once it is open), so the others escort it.
//     The carrier walks to its own team's capture zone by itself
//     (CTFBot::GetFlagCaptureZone), so the zones become the robots' side's;
//     the map's zone belongs to no team;
//   - in Mann vs. Machine a zone never captures on a touch (CCaptureZone::
//     ShimTouch). For the one touch of an open zone by a carrier of the
//     attacking side during a wave the mode is off, as for a BLU human's
//     deploy (bomb_capture.inc), and TF2 delivers as on any sd_ map: the flag
//     captured, the zone's outputs that launch the rocket;
//   - the delivery is the attackers' objective (AotAttackersReachedObjective,
//     "sd"): the wave is lost. The map's own round win is removed on AOT maps
//     (map_rules.inc), so the wave ends the Mann vs. Machine way;
//   - the humans stop it as in the official mode: a killed carrier drops the
//     Australium, the elevator goes down, and the Australium goes home when
//     its return time runs out. Every wave starts with it home (the map's
//     ReturnBetweenWaves, and the round restart of a lost wave).
// With the humans attacking as BLU (blu_attack.inc) they carry it, their
// delivery wins them the wave, and the robots guard the Australium or the way
// to the rocket.
// Owned by the Special Delivery helper. Called from mode_goals.inc only on
// this mode. Included from aot.sp, after outcome.inc.

// TF_FLAGTYPE_RESOURCE_CONTROL in the SDK's ETFFlagType: Special Delivery.
#define AOT_SD_FLAG_TYPE 4
// item_teamflag m_nFlagStatus: carried.
#define AOT_SD_FLAG_STOLEN 1
#define AOT_SD_MAX_ZONES 4
// The objective's name for outcome.inc.
#define AOT_SD_OBJECTIVE "sd"
// The marker's kinds (objective.inc keeps 7 characters): on the loose
// Australium, and on the way to the rocket while a robot carries it.
#define AOT_SD_KIND_FLAG "aussie"
#define AOT_SD_KIND_ROCKET "rocket"

// Capture zones whose touch is hooked, as entity references.
int g_AotSdZones[AOT_SD_MAX_ZONES] = {INVALID_ENT_REFERENCE, ...};
// The carrier whose zone touch runs with Mann vs. Machine off right now.
int g_AotSdDeliverer = -1;
bool g_AotSdEventHooked;
// What the robots' goal was last put on: a marker kind, or "" (a player).
char g_AotSdGoalWhat[12];
float g_NextAotSdTraceAt;

// ---- The Australium ----------------------------------------------------------------

// The map's Australium, or -1. AOT's markers are flags too, of the bomb's type.
int FindAotSdAustralium()
{
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        if (!IsAotMarkerFlag(flag) && GetEntProp(flag, Prop_Send, "m_nType") == AOT_SD_FLAG_TYPE)
        {
            return flag;
        }
    }
    return -1;
}

// The player carrying the Australium, or -1.
int GetAotSdCarrier(int flag)
{
    if (GetEntProp(flag, Prop_Send, "m_nFlagStatus") != AOT_SD_FLAG_STOLEN)
    {
        return -1;
    }
    int owner = GetEntPropEnt(flag, Prop_Send, "m_hOwnerEntity");
    return IsAotClient(owner) ? owner : -1;
}

// The Australium this client carries, or -1.
int GetAotSdCarried(int client)
{
    int flag = GetEntPropEnt(client, Prop_Send, "m_hItem");
    if (flag <= MaxClients || !IsValidEntity(flag) || !HasEntProp(flag, Prop_Send, "m_nType"))
    {
        return -1;
    }
    return GetEntProp(flag, Prop_Send, "m_nType") == AOT_SD_FLAG_TYPE ? flag : -1;
}

// ---- The way to the rocket ---------------------------------------------------------

bool IsAotSdZoneOpen(int zone)
{
    return !GetEntProp(zone, Prop_Data, "m_bDisabled");
}

// Where the carrier goes: an open capture zone, else what carries it there (the
// elevator's func_flagdetectionzone), else a closed zone. False with none.
bool FindAotSdDelivery(float origin[3], char[] what, int maxlen)
{
    int closed = -1;
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        if (IsAotSdZoneOpen(zone))
        {
            GetAotEntityCenter(zone, origin);
            strcopy(what, maxlen, "zone");
            return true;
        }
        closed = zone;
    }
    int lift = FindEntityByClassname(-1, "func_flagdetectionzone");
    if (lift != -1 && !GetEntProp(lift, Prop_Data, "m_bDisabled"))
    {
        GetAotEntityCenter(lift, origin);
        strcopy(what, maxlen, "lift");
        return true;
    }
    if (closed != -1)
    {
        GetAotEntityCenter(closed, origin);
        strcopy(what, maxlen, "zone_closed");
        return true;
    }
    return false;
}

// Every zone becomes the attacking side's, and its touch is hooked once.
void KeepAotSdZones()
{
    int side = GetAotAttackSide();
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        int team = GetEntProp(zone, Prop_Send, "m_iTeamNum");
        if (team != side)
        {
            SetEntProp(zone, Prop_Send, "m_iTeamNum", side);
            AotTrace("aot_sd_zone", "zone=%d team=%d now=%d open=%d", zone, team, side, IsAotSdZoneOpen(zone));
        }
        HookAotSdZone(zone);
    }
}

void HookAotSdZone(int zone)
{
    int ref = AotEntRef(zone);
    int slot = -1;
    for (int index = 0; index < AOT_SD_MAX_ZONES; index++)
    {
        if (g_AotSdZones[index] == ref)
        {
            return;
        }
        if (slot == -1 && EntRefToEntIndex(g_AotSdZones[index]) == INVALID_ENT_REFERENCE)
        {
            slot = index;
        }
    }
    if (slot == -1)
    {
        return;
    }
    g_AotSdZones[slot] = ref;
    SDKHook(zone, SDKHook_Touch, OnAotSdZoneTouch);
    SDKHook(zone, SDKHook_TouchPost, OnAotSdZoneTouchPost);
}

// Before the zone's own touch: a carrier of the attacking side in an open zone
// during a wave delivers, with Mann vs. Machine off for this touch.
public Action OnAotSdZoneTouch(int zone, int other)
{
    if (!IsAotClient(other) || g_AotSdDeliverer != -1 || !g_AotRuntime || GetClientTeam(other) != GetAotAttackSide()
        || GetAotSdCarried(other) == -1 || !IsAotSdZoneOpen(zone) || !IsAotWaveRunning())
    {
        return Plugin_Continue;
    }
    g_AotSdDeliverer = other;
    GameRules_SetProp("m_bPlayingMannVsMachine", 0);
    return Plugin_Continue;
}

public void OnAotSdZoneTouchPost(int zone, int other)
{
    if (g_AotSdDeliverer != -1 && other == g_AotSdDeliverer)
    {
        GuardAotSdMode();
    }
}

// The mode is never left off past a touch.
void GuardAotSdMode()
{
    if (g_AotSdDeliverer != -1)
    {
        g_AotSdDeliverer = -1;
        GameRules_SetProp("m_bPlayingMannVsMachine", 1);
    }
}

// The Australium's pickups, drops and returns, for a test; its delivery is the
// objective. The delivery comes in the zone's touch, with the mode off, so it
// is reported on the next frame, before outcome.inc reads the same capture.
public Action OnAotSdFlagEvent(Event event, const char[] name, bool dontBroadcast)
{
    if (GetAotMapMode() != AOT_MAPMODE_SD)
    {
        return Plugin_Continue;
    }
    int client = event.GetInt("player");
    int type = event.GetInt("eventtype");
    bool carried = IsAotClient(client) && GetAotSdCarried(client) != -1;
    AotTrace("aot_sd_flag", "event=%d client=%d team=%d robot=%d carried=%d delivering=%d wave=%d", type, client,
        IsAotClient(client) ? GetClientTeam(client) : -1, IsAotRobot(client), carried, client == g_AotSdDeliverer, GetAotWave());
    if (type == AOT_FLAGEVENT_CAPTURE && (carried || client == g_AotSdDeliverer) && IsAotClient(client) && GetClientTeam(client) == GetAotAttackSide())
    {
        DataPack pack = new DataPack();
        pack.WriteCell(GetClientUserId(client));
        int zone = FindAotCaptureZone(client);
        pack.WriteCell(zone != -1 ? AotEntRef(zone) : INVALID_ENT_REFERENCE);
        RequestFrame(Frame_AotSdDelivered, pack);
    }
    return Plugin_Continue;
}

public void Frame_AotSdDelivered(DataPack pack)
{
    pack.Reset();
    int client = GetClientOfUserId(pack.ReadCell());
    int zone = EntRefToEntIndex(pack.ReadCell());
    delete pack;
    GuardAotSdMode();
    LogMessage("AOT: %s delivered the Australium on %s in wave %d", IsAotClient(client) ? (IsAotRobot(client) ? "a robot" : "a human") : "the attackers",
        g_AotMap, GetAotWave());
    AotAttackersReachedObjective(client > 0 ? client : -1, zone != INVALID_ENT_REFERENCE ? zone : -1, AOT_SD_OBJECTIVE);
}

// ---- The goal ----------------------------------------------------------------------

// Where the robots' marker goes on this mode and what it is. False hands the
// robots back to the usual goal (robot_goal.inc): a RED player, while the
// Australium is switched off.
bool FindAotSdGoal(float origin[3], char[] kind, int maxlen)
{
    int flag = FindAotSdAustralium();
    if (flag == -1)
    {
        return false;
    }
    int carrier = GetAotSdCarrier(flag);
    if (carrier != -1 && GetClientTeam(carrier) == GetAotAttackSide())
    {
        char what[12];
        if (FindAotSdDelivery(origin, what, sizeof(what)))
        {
            DropAotGoalToGround(origin);
            strcopy(kind, maxlen, AOT_SD_KIND_ROCKET);
            SetAotSdGoalWhat(AOT_SD_KIND_ROCKET);
            return true;
        }
    }
    else if (carrier == -1 && !GetEntProp(flag, Prop_Send, "m_bDisabled"))
    {
        GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", origin);
        origin[2] += 16.0;
        DropAotGoalToGround(origin);
        strcopy(kind, maxlen, AOT_SD_KIND_FLAG);
        SetAotSdGoalWhat(AOT_SD_KIND_FLAG);
        return true;
    }
    SetAotSdGoalWhat("");
    return false;
}

void SetAotSdGoalWhat(const char[] what)
{
    if (!StrEqual(what, g_AotSdGoalWhat))
    {
        strcopy(g_AotSdGoalWhat, sizeof(g_AotSdGoalWhat), what);
        AotTrace("aot_sd_goal", "goal=%s", what[0] != '\0' ? what : "player");
    }
}

// ---- The tick ----------------------------------------------------------------------

// Every AOT tick (0.5 s) while this mode's map runs: objective state, wave loss.
void TickAotSd()
{
    GuardAotSdMode();
    if (!g_AotRuntime || !IsAotMvmGame())
    {
        return;
    }
    int flag = FindAotSdAustralium();
    if (flag == -1)
    {
        return;
    }
    if (!g_AotSdEventHooked)
    {
        g_AotSdEventHooked = true;
        HookEvent("teamplay_flag_event", OnAotSdFlagEvent, EventHookMode_Pre);
    }
    KeepAotSdZones();
    if (IsAotWaveRunning() && AotDue(g_NextAotSdTraceAt, 5.0))
    {
        TraceAotSd(flag);
    }
}

// For a test: where the Australium and its carrier are, and the way to the rocket.
void TraceAotSd(int flag)
{
    float at[3];
    float place[3];
    char what[12];
    int carrier = GetAotSdCarrier(flag);
    if (carrier != -1)
    {
        GetClientAbsOrigin(carrier, at);
    }
    else
    {
        GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", at);
    }
    bool way = FindAotSdDelivery(place, what, sizeof(what));
    AotTrace("aot_sd", "wave=%d status=%d off=%d carrier=%d robot=%d at=%.0f,%.0f,%.0f way=%s gap=%.0f way_at=%.0f,%.0f,%.0f goal=%s",
        GetAotWave(), GetEntProp(flag, Prop_Send, "m_nFlagStatus"), GetEntProp(flag, Prop_Send, "m_bDisabled"), carrier, IsAotRobot(carrier),
        at[0], at[1], at[2], way ? what : "none", way ? GetVectorDistance(at, place) : -1.0, place[0], place[1], place[2],
        g_AotSdGoalWhat[0] != '\0' ? g_AotSdGoalWhat : "player");
}

// Map end: forget everything this mode kept.
void ResetAotSd()
{
    GuardAotSdMode();
    g_NextAotSdTraceAt = 0.0;
    g_AotSdGoalWhat[0] = '\0';
    for (int index = 0; index < AOT_SD_MAX_ZONES; index++)
    {
        g_AotSdZones[index] = INVALID_ENT_REFERENCE;
    }
}
