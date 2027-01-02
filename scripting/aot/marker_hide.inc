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
// and its return clock are not sent to players at all: FL_EDICT_DONTSEND, the
// engine's own state for an entity nobody gets. Taking FL_EDICT_ALWAYS off and
// refusing in SourceMod's SetTransmit hook is not enough: without a state TF2
// asks the flag itself (CBaseEntity::ShouldTransmit), which answers by setting
// FL_EDICT_ALWAYS again (CCaptureFlag::UpdateTransmitState), so only the first
// player of that frame was refused and everyone else saw the icon (#43). A
// flag that is dropped or switched on also sets it again; AOT puts it right
// after each such change and after each of the flag's thinks.
// RED's intel on a CTF map is hidden the same way (below).
// Included from aot.sp, after objective.inc.

bool g_AotMarkerHiddenLogged;

// The marker, made a moment ago: no player gets it from now on.
void HideAotMarkerFromPlayers(int flag)
{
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
    SetAotEntitySent(entity, false);
}

// ---- RED's intel on a CTF map ------------------------------------------------
// The robots go for RED's intel (red_intel.inc), and RED saw it in their base
// and on their HUD. Until 1.0.0 AOT took both intels off a CTF map and gave
// the robots a bomb of their own, so RED never saw an intel (players asked for
// that back). Now RED is not sent their intel while nobody carries it: not at
// home, not where a robot dropped it, and not its return clock. Once a robot
// carries it, everyone sees it, to know which robot to stop. While the humans
// attack as BLU (blu_attack.inc) it is always sent: they have to find and
// carry it, and only robots play RED.
//
// Not sending it is not enough for a player whose game already has it: from
// the map's first seconds, before the mission is loaded, or from a carry. The
// game keeps its last copy of a flag TF2 stops sending, and the HUD goes on
// drawing the intel icon and its arrow for it (CTFHudFlagObjectives looks at
// every flag the game knows, sent or not). The HUD leaves out a flag that is
// switched off. So an intel players have is first switched off for
// AOT_INTEL_LEAVE seconds, which reaches them, then no longer sent and
// switched on again for the robots: the players' last copy is an off one.

// TF2's m_nFlagStatus of a carried flag.
#define AOT_FLAG_STOLEN 1

int g_AotHiddenIntel[AOT_MAX_RED_INTEL] = {INVALID_ENT_REFERENCE, ...};
bool g_AotIntelHiddenLogged;
// Seconds an intel stays switched off before it is no longer sent.
#define AOT_INTEL_LEAVE 1.0
// RED's game has this intel, switched on, from before or from a carry.
bool g_AotIntelShown[AOT_MAX_RED_INTEL];
// When the switched-off second of this intel ends; 0 when it is not in one.
float g_AotIntelLeaveAt[AOT_MAX_RED_INTEL];

// A RED intel FindAotRedIntel found, or one being made now (fresh: no
// player's game has it yet): hooked once.
void HideAotRedIntelFromRed(int flag, bool fresh = false)
{
    int ref = AotEntRef(flag);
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
    g_AotIntelShown[free] = !fresh;
    g_AotIntelLeaveAt[free] = 0.0;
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
    if (!g_AotIntelHiddenLogged && !IsAotBluAttack())
    {
        g_AotIntelHiddenLogged = true;
        LogMessage("AOT: RED's intel on %s is not sent to players while nobody carries it", g_AotMap);
    }
}

// Every frame (red_intel.inc) and after the flag's thinks: a carried intel
// goes to everyone as TF2 sends it; a loose one to nobody, once RED's game no
// longer shows it.
public void SyncAotRedIntelSent(int flag)
{
    int index = FindAotHiddenIntel(flag);
    if (index == -1)
    {
        return;
    }
    if (!IsAotRedIntel(flag))
    {
        // A side switch made it the attackers' own: off for good
        // (KeepAotRobotIntelOff) and sent to everyone again.
        if (g_AotIntelLeaveAt[index] > 0.0)
        {
            g_AotIntelLeaveAt[index] = 0.0;
            RememberAotZoneOff(flag);
        }
        g_AotIntelShown[index] = true;
        SetAotEntitySent(flag, true);
        return;
    }
    if (IsAotBluAttack() || GetEntProp(flag, Prop_Send, "m_nFlagStatus") == AOT_FLAG_STOLEN)
    {
        EndAotIntelLeave(index, flag);
        g_AotIntelShown[index] = true;
    }
    SetAotEntitySent(flag, g_AotIntelShown[index]);
}

// Each frame for a loose intel RED's game has: off for a second, then unsent.
// Not from the flag's own touch or event, where TF2 is still changing it.
void TickAotIntelLeave(int index, int flag)
{
    if (!g_AotIntelShown[index] || IsAotBluAttack() || !IsAotRedIntel(flag) || GetEntProp(flag, Prop_Send, "m_nFlagStatus") == AOT_FLAG_STOLEN)
    {
        return;
    }
    if (g_AotIntelLeaveAt[index] == 0.0)
    {
        if (GetEntProp(flag, Prop_Send, "m_bDisabled"))
        {
            // The map has it off already, and players were sent that.
            g_AotIntelShown[index] = false;
            return;
        }
        SetEntProp(flag, Prop_Send, "m_bVisibleWhenDisabled", 0);
        AcceptEntityInput(flag, "Disable");
        g_AotIntelLeaveAt[index] = GetGameTime() + AOT_INTEL_LEAVE;
        AotTrace("intel_leave", "flag=%d", flag);
    }
    else if (GetGameTime() >= g_AotIntelLeaveAt[index])
    {
        EndAotIntelLeave(index, flag);
        g_AotIntelShown[index] = false;
        // On again and at home would hand it to a robot that just spawned.
        HoldAotRedIntelDropped();
        AotTrace("intel_hidden", "flag=%d", flag);
    }
}

// TF2 sets FL_EDICT_ALWAYS as it switches the flag on: the caller puts that
// right in the same frame.
void EndAotIntelLeave(int index, int flag)
{
    if (g_AotIntelLeaveAt[index] > 0.0)
    {
        g_AotIntelLeaveAt[index] = 0.0;
        AcceptEntityInput(flag, "Enable");
    }
}

// Switched off only for its leaving second: still the robots' goal.
bool IsAotIntelLeaving(int flag)
{
    int index = FindAotHiddenIntel(flag);
    return index != -1 && g_AotIntelLeaveAt[index] > 0.0;
}

// To every player, wherever they are, or to none.
void SetAotEntitySent(int entity, bool sent)
{
    int flags = GetEdictFlags(entity);
    int wanted = (flags & ~(FL_EDICT_ALWAYS | FL_EDICT_DONTSEND | FL_EDICT_PVSCHECK)) | (sent ? FL_EDICT_ALWAYS : FL_EDICT_DONTSEND);
    if (wanted != flags)
    {
        SetEdictFlags(entity, wanted);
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
        for (int index = 0; index < AOT_MAX_RED_INTEL; index++)
        {
            int flag = EntRefToEntIndex(g_AotHiddenIntel[index]);
            if (flag != INVALID_ENT_REFERENCE)
            {
                SyncAotRedIntelSent(flag);
            }
        }
    }
}

void SyncAotHiddenIntel()
{
    for (int index = 0; index < AOT_MAX_RED_INTEL; index++)
    {
        int flag = EntRefToEntIndex(g_AotHiddenIntel[index]);
        if (flag != INVALID_ENT_REFERENCE)
        {
            TickAotIntelLeave(index, flag);
            SyncAotRedIntelSent(flag);
        }
    }
}

int FindAotHiddenIntel(int entity)
{
    int ref = AotEntRef(entity);
    for (int index = 0; index < AOT_MAX_RED_INTEL; index++)
    {
        if (g_AotHiddenIntel[index] == ref)
        {
            return index;
        }
    }
    return -1;
}

// Every entity as it is made (aot.sp's OnEntityCreated): the return clock a
// dropped flag puts over itself is checked once it has its owner. A round
// restart makes the map's flags again: an intel is hidden as it spawns, before
// the frame goes out, not up to half a second later (FindAotRedIntel).
void HandleAotMarkerEntityCreated(int entity, const char[] classname)
{
    if (StrEqual(classname, "item_teamflag_return_icon"))
    {
        SDKHook(entity, SDKHook_SpawnPost, OnAotReturnIconSpawned);
    }
    else if (g_AotRuntime && StrEqual(classname, "item_teamflag"))
    {
        SDKHook(entity, SDKHook_SpawnPost, OnAotIntelSpawned);
    }
}

public void OnAotIntelSpawned(int flag)
{
    if (!g_AotRuntime)
    {
        return;
    }
    if (IsAotRedIntel(flag))
    {
        HideAotRedIntelFromRed(flag, true);
    }
    else if (IsAotAttackersOwnIntel(flag))
    {
        KeepAotRobotIntelOff(flag);
    }
}

public void OnAotReturnIconSpawned(int icon)
{
    int owner = GetEntPropEnt(icon, Prop_Data, "m_hOwnerEntity");
    bool hidden = owner > MaxClients && !IsAotBluAttack() && FindAotHiddenIntel(owner) != -1;
    if (hidden || (owner > MaxClients && IsAotMarkerFlag(owner)))
    {
        KeepAotEntityUnsent(icon);
    }
}

void OnAotMarkerHideMapStart()
{
    g_AotMarkerHiddenLogged = false;
    g_AotIntelHiddenLogged = false;
    g_AotIntelOffMeshLogged = false;
    for (int index = 0; index < AOT_MAX_RED_INTEL; index++)
    {
        g_AotHiddenIntel[index] = INVALID_ENT_REFERENCE;
        g_AotIntelShown[index] = false;
        g_AotIntelLeaveAt[index] = 0.0;
    }
}
