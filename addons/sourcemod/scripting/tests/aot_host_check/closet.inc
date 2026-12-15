// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_CLOSET_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_CLOSET_INCLUDED

// The AOT host check: the humans' resupply cabinets work, in wave 1 and
// between waves. The stand-in is hurt to 1 health and its primary weapon
// emptied, then put inside each cabinet (func_regenerate) the humans may use,
// one at a time: a cabinet works when it gave the health and the ammo back
// (CRegenerateZone::Touch, CTFPlayer::Regenerate). TF2 lets a player use a
// cabinet once every 3 seconds: the stand-in stays in each cabinet for
// CLOSET_READ, longer than that, so a touch on the way (its place between
// cabinets may be inside one) cannot hide a cabinet that works.
// Lines:
//   [HOSTCHECK] CLOSETENT map=<map> i=<entity> team=<team> disabled=<0|1>
//               at=<centre> station=<an upgrade station on the same brush>
//               room=<in a spawn room of the humans>
//   [HOSTCHECK] CLOSET map=<map> phase=<wave|between> i=<entity>
//               health=<before>-><after> ammo=<before>-><after> zone=<the
//               upgrade zone was on> state=<round state> ok=<0|1>
//   [HOSTCHECK] CLOSETS map=<map> phase=<wave|between> cabinets=<the humans
//               may use> tried=<n> ok=<n>
// A map fails when a cabinet in the humans' spawn room gave nothing back.
// Included from aot_host_check.sp after play.inc, which starts it.

#define CLOSET_MAX 6
#define CLOSET_GAP 4.0
#define CLOSET_READ 3.5

int g_Closets[CLOSET_MAX];
bool g_ClosetInRoom[CLOSET_MAX];
int g_ClosetCount;
int g_ClosetNext;
int g_ClosetOk;
int g_ClosetTried;
bool g_ClosetBusy;
char g_ClosetPhase[8];
float g_ClosetHome[3];
int g_ClosetHealth;
int g_ClosetAmmo;
float g_ClosetStill[3];

void ResetClosets()
{
    g_ClosetBusy = false;
    g_ClosetCount = 0;
}

bool ClosetBusy()
{
    return g_ClosetBusy;
}

void ClosetCentre(int entity, float centre[3])
{
    float origin[3];
    float mins[3];
    float maxs[3];
    GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
    GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
    for (int axis = 0; axis < 3; axis++)
    {
        centre[axis] = origin[axis] + (mins[axis] + maxs[axis]) / 2.0;
    }
}

bool ClosetHasStation(int cabinet)
{
    char model[32];
    char other[32];
    GetEntPropString(cabinet, Prop_Data, "m_ModelName", model, sizeof(model));
    int station = -1;
    while ((station = FindEntityByClassname(station, "func_upgradestation")) != -1)
    {
        GetEntPropString(station, Prop_Data, "m_ModelName", other, sizeof(other));
        if (StrEqual(model, other))
        {
            return true;
        }
    }
    return false;
}

bool ClosetInHumanRoom(const float centre[3])
{
    int room = -1;
    while ((room = FindEntityByClassname(room, "func_respawnroom")) != -1)
    {
        if (GetEntProp(room, Prop_Send, "m_iTeamNum") != HumanSide())
        {
            continue;
        }
        TR_ClipRayToEntity(centre, centre, MASK_ALL, RayType_EndPoint, room);
        if (TR_StartSolid() || TR_DidHit())
        {
            return true;
        }
    }
    return false;
}

void StartClosets(const char[] phase, int standIn)
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    strcopy(g_ClosetPhase, sizeof(g_ClosetPhase), phase);
    g_ClosetCount = 0;
    g_ClosetNext = 0;
    g_ClosetOk = 0;
    g_ClosetTried = 0;
    int usable = 0;
    int cabinet = -1;
    while ((cabinet = FindEntityByClassname(cabinet, "func_regenerate")) != -1)
    {
        float centre[3];
        ClosetCentre(cabinet, centre);
        int team = GetEntProp(cabinet, Prop_Send, "m_iTeamNum");
        bool disabled = GetEntProp(cabinet, Prop_Data, "m_bDisabled") != 0;
        bool room = ClosetInHumanRoom(centre);
        PrintToServer("[HOSTCHECK] CLOSETENT map=%s phase=%s i=%d team=%d disabled=%d at=%.0f,%.0f,%.0f station=%d room=%d",
            map, phase, cabinet, team, disabled, centre[0], centre[1], centre[2], ClosetHasStation(cabinet), room);
        if (disabled || (team != 0 && team != HumanSide()))
        {
            continue;
        }
        usable++;
        // The humans' spawn rooms first: those are the ones a player expects.
        if (g_ClosetCount < CLOSET_MAX && (room || g_ClosetCount < CLOSET_MAX / 2))
        {
            g_ClosetInRoom[g_ClosetCount] = room;
            g_Closets[g_ClosetCount++] = EntIndexToEntRef(cabinet);
        }
    }
    if (standIn <= 0 || !IsPlayerAlive(standIn) || g_ClosetCount == 0)
    {
        PrintToServer("[HOSTCHECK] CLOSETS map=%s phase=%s cabinets=%d tried=0 ok=0", map, phase, usable);
        return;
    }
    GetClientAbsOrigin(standIn, g_ClosetHome);
    g_ClosetBusy = true;
    CreateTimer(0.1, Timer_ClosetEmpty, usable, TIMER_FLAG_NO_MAPCHANGE);
}

int ClosetPrimaryAmmo(int client, bool empty)
{
    int weapon = GetPlayerWeaponSlot(client, 0);
    if (weapon == -1)
    {
        return -1;
    }
    int type = GetEntProp(weapon, Prop_Send, "m_iPrimaryAmmoType");
    if (type < 0)
    {
        return -1;
    }
    if (empty)
    {
        SetEntProp(weapon, Prop_Send, "m_iClip1", 0);
        SetEntProp(client, Prop_Send, "m_iAmmo", 0, _, type);
    }
    return GetEntProp(client, Prop_Send, "m_iAmmo", _, type) + GetEntProp(weapon, Prop_Send, "m_iClip1");
}

// Empty the stand-in, then put it in the next cabinet.
public Action Timer_ClosetEmpty(Handle timer, int usable)
{
    int standIn = StandIn();
    int cabinet = g_ClosetNext < g_ClosetCount ? EntRefToEntIndex(g_Closets[g_ClosetNext]) : -1;
    if (g_ClosetNext >= g_ClosetCount || standIn <= 0 || !IsPlayerAlive(standIn))
    {
        if (standIn > 0 && IsPlayerAlive(standIn))
        {
            TeleportEntity(standIn, g_ClosetHome, NULL_VECTOR, g_ClosetStill);
        }
        char map[PLATFORM_MAX_PATH];
        GetCurrentMap(map, sizeof(map));
        PrintToServer("[HOSTCHECK] CLOSETS map=%s phase=%s cabinets=%d tried=%d ok=%d", map, g_ClosetPhase, usable, g_ClosetTried, g_ClosetOk);
        g_ClosetBusy = false;
        return Plugin_Stop;
    }
    if (cabinet == INVALID_ENT_REFERENCE)
    {
        g_ClosetNext++;
        CreateTimer(0.1, Timer_ClosetEmpty, usable, TIMER_FLAG_NO_MAPCHANGE);
        return Plugin_Stop;
    }
    SetEntityHealth(standIn, 1);
    g_ClosetHealth = GetClientHealth(standIn);
    g_ClosetAmmo = ClosetPrimaryAmmo(standIn, true);
    float centre[3];
    ClosetCentre(cabinet, centre);
    TeleportEntity(standIn, centre, NULL_VECTOR, g_ClosetStill);
    CreateTimer(CLOSET_READ, Timer_ClosetRead, usable, TIMER_FLAG_NO_MAPCHANGE);
    return Plugin_Stop;
}

public Action Timer_ClosetRead(Handle timer, int usable)
{
    int standIn = StandIn();
    int cabinet = EntRefToEntIndex(g_Closets[g_ClosetNext]);
    if (standIn > 0 && IsPlayerAlive(standIn) && cabinet != INVALID_ENT_REFERENCE)
    {
        int health = GetClientHealth(standIn);
        int ammo = ClosetPrimaryAmmo(standIn, false);
        bool ok = health > g_ClosetHealth && (g_ClosetAmmo == -1 || ammo > g_ClosetAmmo);
        g_ClosetTried++;
        g_ClosetOk += ok ? 1 : 0;
        char map[PLATFORM_MAX_PATH];
        GetCurrentMap(map, sizeof(map));
        PrintToServer("[HOSTCHECK] CLOSET map=%s phase=%s i=%d room=%d health=%d->%d ammo=%d->%d zone=%d state=%d ok=%d",
            map, g_ClosetPhase, cabinet, g_ClosetInRoom[g_ClosetNext], g_ClosetHealth, health, g_ClosetAmmo, ammo,
            GetEntProp(standIn, Prop_Send, "m_bInUpgradeZone"), view_as<int>(GameRules_GetRoundState()), ok);
        // Out of the cabinet until the next one.
        TeleportEntity(standIn, g_ClosetHome, NULL_VECTOR, g_ClosetStill);
    }
    g_ClosetNext++;
    CreateTimer(CLOSET_GAP - CLOSET_READ, Timer_ClosetEmpty, usable, TIMER_FLAG_NO_MAPCHANGE);
    return Plugin_Stop;
}
