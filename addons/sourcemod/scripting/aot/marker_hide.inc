// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MARKER_HIDE_INCLUDED
    #endinput
#endif
#define _AOT_MARKER_HIDE_INCLUDED

// AOT: the robots' marker (objective.inc) is a real flag, and TF2 sends every
// flag to every player so the HUD can show it. On a Payload, control point or
// King of the Hill map players saw a CTF intel icon at the bottom of the
// screen, and over the cart a flag's return clock, for a flag nobody can take.
// Only the robots use the marker, and they run on the server, so the marker
// and its return clock are not sent to players at all. Nothing in the engine
// changes: SourceMod's SetTransmit hook, which TF2 asks only for an entity
// without FL_EDICT_ALWAYS. A flag sets that flag on itself
// (CCaptureFlag::UpdateTransmitState); AOT takes it off after each change
// that can set it again, and after each of the flag's thinks.
// RED's intel on a CTF map is hidden from RED the same way (below).
// Included from aot.sp, after objective.inc.

bool g_AotMarkerHiddenLogged;

// The marker, made a moment ago: no player gets it from now on.
void HideAotMarkerFromPlayers(int flag)
{
    SDKHook(flag, SDKHook_SetTransmit, OnAotHiddenTransmit);
    SDKHook(flag, SDKHook_ThinkPost, KeepAotEntityUnsent);
    KeepAotEntityUnsent(flag);
    if (!g_AotMarkerHiddenLogged)
    {
        g_AotMarkerHiddenLogged = true;
        LogMessage("AOT: the robots' marker on %s is not sent to players (no flag icon on their HUD)", g_AotMap);
    }
}

public void KeepAotEntityUnsent(int entity)
{
    int flags = GetEdictFlags(entity);
    if (flags & FL_EDICT_ALWAYS)
    {
        SetEdictFlags(entity, flags & ~FL_EDICT_ALWAYS);
    }
}

public Action OnAotHiddenTransmit(int entity, int client)
{
    return Plugin_Handled;
}

// ---- RED's intel on a CTF map ------------------------------------------------
// The robots go for RED's intel (objective.inc), and RED saw it in their base
// and on their HUD. Until 1.0.0 AOT took both intels off a CTF map and gave
// the robots a bomb of their own, so RED never saw an intel (players asked for
// that back). Now RED is not sent their intel while nobody carries it: not at
// home, not where a robot dropped it, and not its return clock. Once a robot
// carries it, everyone sees it, to know which robot to stop. BLU's players
// always see it: on BLU (team mode) they have to find and carry it.

// TF2's m_nFlagStatus of a carried flag.
#define AOT_FLAG_STOLEN 1

int g_AotHiddenIntel[AOT_MAX_RED_INTEL] = {INVALID_ENT_REFERENCE, ...};
bool g_AotIntelHiddenLogged;

// A RED intel FindAotRedIntel found: hooked once.
void HideAotRedIntelFromRed(int flag)
{
    int ref = EntIndexToEntRef(flag);
    int free = -1;
    for (int index = 0; index < AOT_MAX_RED_INTEL; index++)
    {
        if (g_AotHiddenIntel[index] == ref)
        {
            return;
        }
        if (free == -1 && EntRefToEntIndex(g_AotHiddenIntel[index]) == INVALID_ENT_REFERENCE)
        {
            free = index;
        }
    }
    if (free == -1)
    {
        return;
    }
    g_AotHiddenIntel[free] = ref;
    SDKHook(flag, SDKHook_SetTransmit, OnAotRedIntelTransmit);
    SDKHook(flag, SDKHook_ThinkPost, SyncAotRedIntelSent);
    // A touch can take it, drop it or send it home in the middle of a frame,
    // and TF2 then sends it to everyone again: put that right before the
    // frame goes out to players, not at the start of the next one.
    SDKHook(flag, SDKHook_StartTouchPost, OnAotRedIntelTouched);
    SDKHook(flag, SDKHook_TouchPost, OnAotRedIntelTouched);
    static bool eventHooked;
    if (!eventHooked)
    {
        eventHooked = HookEventEx("teamplay_flag_event", OnAotRedIntelEvent);
    }
    SyncAotRedIntelSent(flag);
    if (!g_AotIntelHiddenLogged)
    {
        g_AotIntelHiddenLogged = true;
        LogMessage("AOT: RED's intel on %s is not sent to RED while nobody carries it", g_AotMap);
    }
}

// Every frame (objective.inc) and after the flag's thinks: a carried intel
// goes to everyone as TF2 sends it; a loose one only past the hook below.
public void SyncAotRedIntelSent(int flag)
{
    if (!IsAotRedIntel(flag))
    {
        return;
    }
    int flags = GetEdictFlags(flag);
    if (GetEntProp(flag, Prop_Send, "m_nFlagStatus") == AOT_FLAG_STOLEN)
    {
        if (!(flags & FL_EDICT_ALWAYS))
        {
            SetEdictFlags(flag, flags | FL_EDICT_ALWAYS);
        }
    }
    else if (flags & FL_EDICT_ALWAYS)
    {
        SetEdictFlags(flag, flags & ~FL_EDICT_ALWAYS);
    }
}

public void OnAotRedIntelTouched(int flag, int other)
{
    HoldAotRedIntelDropped();
    SyncAotRedIntelSent(flag);
}

// Picked up, dropped, sent home or captured.
public void OnAotRedIntelEvent(Event event, const char[] name, bool dontBroadcast)
{
    if (g_AotRedIntelCount > 0 && g_AotRuntime)
    {
        HoldAotRedIntelDropped();
        SyncAotHiddenIntel();
    }
}

void SyncAotHiddenIntel()
{
    for (int index = 0; index < AOT_MAX_RED_INTEL; index++)
    {
        int flag = EntRefToEntIndex(g_AotHiddenIntel[index]);
        if (flag != INVALID_ENT_REFERENCE)
        {
            SyncAotRedIntelSent(flag);
        }
    }
}

bool IsAotHiddenIntel(int entity)
{
    int ref = EntIndexToEntRef(entity);
    for (int index = 0; index < AOT_MAX_RED_INTEL; index++)
    {
        if (g_AotHiddenIntel[index] == ref)
        {
            return true;
        }
    }
    return false;
}

// Reversed (robot_team.inc), the hidden intel is BLU's, kept from BLU and
// shown to RED's robots; an intel that is no longer the robots' goal after a
// side switch goes to everyone again. With the humans attacking as BLU
// (blu_attack.inc) RED's intel is theirs to take: shown to BLU, not RED.
public Action OnAotRedIntelTransmit(int entity, int client)
{
    if (!IsAotRedIntel(entity) || GetEntProp(entity, Prop_Send, "m_nFlagStatus") == AOT_FLAG_STOLEN || GetClientTeam(client) == GetAotAttackSide())
    {
        return Plugin_Continue;
    }
    return Plugin_Handled;
}

// The return clock over a dropped RED intel: the attacking side only.
public Action OnAotIntelIconTransmit(int entity, int client)
{
    return GetClientTeam(client) == GetAotAttackSide() ? Plugin_Continue : Plugin_Handled;
}

// Every entity as it is made (aot.sp's OnEntityCreated): the return clock a
// dropped flag puts over itself is checked once it has its owner.
void HandleAotMarkerEntityCreated(int entity, const char[] classname)
{
    if (StrEqual(classname, "item_teamflag_return_icon"))
    {
        SDKHook(entity, SDKHook_SpawnPost, OnAotReturnIconSpawned);
    }
}

public void OnAotReturnIconSpawned(int icon)
{
    int owner = GetEntPropEnt(icon, Prop_Data, "m_hOwnerEntity");
    int marker = GetAotMarker();
    if (marker != -1 && owner == marker)
    {
        SDKHook(icon, SDKHook_SetTransmit, OnAotHiddenTransmit);
        KeepAotEntityUnsent(icon);
    }
    else if (owner > MaxClients && IsAotHiddenIntel(owner))
    {
        SDKHook(icon, SDKHook_SetTransmit, OnAotIntelIconTransmit);
        KeepAotEntityUnsent(icon);
    }
}

void OnAotMarkerHideMapStart()
{
    g_AotMarkerHiddenLogged = false;
    g_AotIntelHiddenLogged = false;
    for (int index = 0; index < AOT_MAX_RED_INTEL; index++)
    {
        g_AotHiddenIntel[index] = INVALID_ENT_REFERENCE;
    }
}
