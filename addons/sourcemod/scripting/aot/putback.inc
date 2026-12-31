// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PUTBACK_INCLUDED
    #endinput
#endif
#define _AOT_PUTBACK_INCLUDED

// AOT: a map put back to the start of its round, between waves and
// without a round restart (putback_record.inc has what it looked like then):
//   - on a payload map the cart goes to the first node of its track, with TF2's own
//     TeleportToPathTrack, and stops;
//   - every control point goes back to its owner at the round start with
//     SetOwner (TF2 lets points change owner at any time in MvM; the point's
//     Reset is no input), and its capture area reads it at the next touch;
//   - what the map removed is made again from the map's own keys
//     (putback_remake.inc);
//   - doors, spawn rooms, triggers, props and paths that are in another state
//     are switched back with their own inputs;
//   - a capture zone the map moved goes back to its place;
//   - each output that fired for the last time gets its uses back;
//   - the watcher reads the track again (RoundActivate), for the HUD;
//   - the map's own flags go home and the scores of a mode with one go to
//     zero;
//   - the setup gates are closed again, and open at the next wave
//     (setup_gates.inc).
// A map's relays may still be waiting (Goldrush's last one takes 15 seconds),
// so all of it is looked at again twice. When the cart or a point is not back
// the round restarts as before, and the log says why.
// Included from aot.sp.

#define AOT_PUTBACK_CHECK_DELAY 1.5
#define AOT_FREE_DOOR_DELAY 0.2
#define AOT_PUTBACK_LAST_DELAY 17.0
// A door with a player this close is in use.
#define AOT_PUTBACK_DOOR_RANGE 250.0
// TS_AT_BOTTOM and TS_GOING_DOWN in the SDK: a door that is or gets closed.
#define AOT_DOOR_CLOSED 1
#define AOT_DOOR_CLOSING 3

// Empty when the map could be put back, else why not.
bool PutAotMapBack(char[] why, int maxlen)
{
    if (g_AotThings == null || g_AotThings.Length == 0)
    {
        strcopy(why, maxlen, "no record of the round start; some maps keep the restart");
        return false;
    }
    int made;
    bool cart = IsAotCartRound();
    if (cart)
    {
        made = RemakeAotCarts();
    }
    // Each watcher on its own cart first, and the robots take the one that is
    // on now (payload_watcher.inc).
    PutAotWatcherTrainsBack();
    ForgetAotLiveWatcher();
    if (cart && !PutAotCartsBack(why, maxlen))
    {
        return false;
    }
    int points = PutAotPointsBack();
    made += RemakeAotThings(false);
    int things = PutAotThingsBack();
    int outputs = PutAotOutputsBack();
    int flags = PutAotFlagsBack();
    PutAotScoresBack();
    CloseAotSetupTimers();
    PutAotWaveTimesBack();
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        AcceptEntityInput(watcher, "RoundActivate");
    }
    ReplanAotTankRoute();
    // A door made again, shut, can be where somebody stands (blu_free.inc).
    CreateTimer(AOT_FREE_DOOR_DELAY, Timer_AotFreeWedged, _, TIMER_FLAG_NO_MAPCHANGE);
    AotTrace("aot_putback", "points=%d made=%d things=%d outputs=%d flags=%d", points, made, things, outputs, flags);
    return true;
}

// A later look: what the map's waiting relays switched since. True when the
// cart and the points are at their start. A cart that rolled on once more is
// sent back at the first look; the last one only judges.
bool CheckAotMapBack(bool last, char[] why, int maxlen)
{
    int made = RemakeAotThings(false);
    int things = PutAotThingsBack() + PutAotWatcherTrainsBack();
    int outputs = PutAotOutputsBack();
    if (made + things + outputs > 0)
    {
        AotTrace("aot_putback_again", "made=%d things=%d outputs=%d", made, things, outputs);
    }
    if (CheckAotCartsBack(why, maxlen))
    {
        return true;
    }
    AotTrace("aot_putback_cart_again", "last=%d why=%s", last, why);
    if (last)
    {
        return false;
    }
    PutAotPointsBack();
    return (!IsAotCartRound() || PutAotCartsBack(why, maxlen)) && CheckAotCartsBack(why, maxlen);
}

// AOT_NO_STATE when the entity was not there at the round start.
int GetAotRecordedState(int entity, int field)
{
    int index = g_AotThings.FindValue(AotEntRef(entity), AotThingState::ref);
    return index != -1 ? g_AotThings.Get(index, field) : AOT_NO_STATE;
}

// ---- States --------------------------------------------------------------------------

int PutAotThingsBack()
{
    int changed;
    AotThingState want;
    AotThingState now;
    for (int index = 0; index < g_AotThings.Length; index++)
    {
        g_AotThings.GetArray(index, want);
        int entity = EntRefToEntIndex(want.ref);
        if (entity == INVALID_ENT_REFERENCE)
        {
            continue;
        }
        ReadAotThing(entity, now);
        int switched = PutAotThingBack(entity, want, now);
        if (switched > 0)
        {
            AotTrace("aot_putback_thing", "class=%s id=%d changes=%d", want.classname, want.hammer, switched);
            changed++;
        }
    }
    ResetAotCounters();
    return changed;
}

int PutAotThingBack(int entity, AotThingState want, AotThingState now)
{
    int changes;
    if (StrEqual(want.classname, "team_round_timer"))
    {
        // Kept for its outputs only (CloseAotSetupTimers).
        return 0;
    }
    bool point = StrEqual(want.classname, "team_control_point");
    bool prop = want.hidden != AOT_NO_STATE;
    if (want.team != now.team && !point)
    {
        SetAotNumber(entity, "SetTeam", want.team, "m_iTeamNum");
        changes++;
    }
    if (StrEqual(want.classname, "item_teamflag"))
    {
        // ctf_foundry switches RED's intel off as it is captured, and on again
        // 25 seconds later: the next wave began without it. Not in the second
        // it leaves the players' HUD (marker_hide.inc).
        if (want.disabled != now.disabled && !IsAotIntelLeaving(entity))
        {
            AcceptEntityInput(entity, want.disabled ? "Disable" : "Enable");
            changes++;
        }
    }
    else if (want.disabled != now.disabled)
    {
        AcceptEntityInput(entity, want.disabled ? "Disable" : "Enable");
        char name[16];
        strcopy(name, sizeof(name), StrEqual(want.classname, "func_brush") ? "m_iDisabled" : "m_bDisabled");
        if (GetEntProp(entity, Prop_Data, name) != want.disabled)
        {
            SetEntProp(entity, Prop_Data, name, want.disabled);
        }
        changes++;
    }
    if (want.locked != now.locked)
    {
        if (point)
        {
            SetVariantInt(want.locked);
            AcceptEntityInput(entity, "SetLocked");
        }
        else
        {
            AcceptEntityInput(entity, want.locked ? "Lock" : "Unlock");
        }
        changes++;
    }
    if (want.active != now.active && PutAotActiveBack(entity, want))
    {
        changes++;
    }
    if (want.path != now.path)
    {
        int flags = GetEntProp(entity, Prop_Data, "m_spawnflags");
        SetEntProp(entity, Prop_Data, "m_spawnflags", (flags & ~AOT_PATH_FLAGS) | want.path);
        changes++;
    }
    if (want.input != now.input)
    {
        SetVariantInt(want.input);
        AcceptEntityInput(entity, "SetValue");
        changes++;
    }
    if (want.point[0] != '\0' && !StrEqual(want.point, now.point, false))
    {
        SetVariantString(want.point);
        AcceptEntityInput(entity, "SetControlPoint");
        changes++;
    }
    if (prop)
    {
        changes += PutAotPropBack(entity, want, now);
    }
    return changes + PutAotZoneBack(entity, want, now) + PutAotDoorBack(entity, want, now);
}

// A map can move its capture zone with its points: once the first point of
// cp_carrier falls, the zone goes under the second one. TF2's robots carry the
// flag to that zone, so in the next wave they passed the first point by and
// stood before the second one's shut doors. Not on Player Destruction maps:
// their zones move all the time, and AOT moves them too (goal_pd_way.inc).
int PutAotZoneBack(int entity, AotThingState want, AotThingState now)
{
    if (!StrEqual(want.classname, "func_capturezone") || GetAotMapMode() == AOT_MAPMODE_PD)
    {
        return 0;
    }
    if (GetEntPropEnt(entity, Prop_Data, "m_hMoveParent") != -1 || GetVectorDistance(want.origin, now.origin) < 1.0)
    {
        return 0;
    }
    TeleportEntity(entity, want.origin, NULL_VECTOR, NULL_VECTOR);
    AotTrace("aot_putback_zone", "id=%d x=%.0f y=%.0f z=%.0f", want.hammer, want.origin[0], want.origin[1], want.origin[2]);
    return 1;
}

void SetAotNumber(int entity, const char[] input, int value, const char[] name)
{
    SetVariantInt(value);
    AcceptEntityInput(entity, input);
    if (GetEntProp(entity, Prop_Data, name) != value)
    {
        SetEntProp(entity, Prop_Data, name, value);
    }
}

bool PutAotActiveBack(int entity, AotThingState want)
{
    if (StrEqual(want.classname, "info_particle_system"))
    {
        AcceptEntityInput(entity, want.active ? "Start" : "Stop");
        return true;
    }
    if (StrEqual(want.classname, "func_nobuild") || StrEqual(want.classname, "func_respawnroom"))
    {
        AcceptEntityInput(entity, want.active ? "SetActive" : "SetInactive");
        return true;
    }
    return false;
}

int PutAotPropBack(int entity, AotThingState want, AotThingState now)
{
    int changes;
    if (want.hidden != now.hidden)
    {
        AcceptEntityInput(entity, want.hidden ? "TurnOff" : "TurnOn");
        changes++;
    }
    if (want.ghost != now.ghost)
    {
        AcceptEntityInput(entity, want.ghost ? "DisableCollision" : "EnableCollision");
        changes++;
    }
    if (want.skin != now.skin)
    {
        SetAotNumber(entity, "Skin", want.skin, "m_nSkin");
        changes++;
    }
    if (want.sequence != now.sequence && !(HasEntProp(entity, Prop_Data, "m_bRandomAnimator") && GetEntProp(entity, Prop_Data, "m_bRandomAnimator")))
    {
        SetEntProp(entity, Prop_Data, "m_nSequence", want.sequence);
        SetEntPropFloat(entity, Prop_Data, "m_flCycle", 0.0);
        changes++;
    }
    return changes;
}

// A door a trigger opens is left alone while somebody stands at it.
int PutAotDoorBack(int entity, AotThingState want, AotThingState now)
{
    if (StrEqual(want.classname, "func_movelinear"))
    {
        return PutAotSlideBack(entity, want, now);
    }
    if (want.toggle == AOT_NO_STATE)
    {
        return 0;
    }
    bool close = want.toggle == AOT_DOOR_CLOSED || want.toggle == AOT_DOOR_CLOSING;
    bool closed = now.toggle == AOT_DOOR_CLOSED || now.toggle == AOT_DOOR_CLOSING;
    if (close == closed || (want.automatic && IsAotPlayerNear(entity)))
    {
        return 0;
    }
    // TF2 does not open a door the map has locked, as Terror Event's first RED
    // spawn has one, so the lock comes off for that moment.
    bool locked = !close && GetEntProp(entity, Prop_Data, "m_bLocked") != 0;
    if (locked)
    {
        AcceptEntityInput(entity, "Unlock");
    }
    AcceptEntityInput(entity, close ? "Close" : "Open");
    if (locked)
    {
        AcceptEntityInput(entity, "Lock");
    }
    return 1;
}

int PutAotSlideBack(int entity, AotThingState want, AotThingState now)
{
    if (GetEntPropEnt(entity, Prop_Data, "m_hMoveParent") != -1 || GetVectorDistance(want.origin, now.origin) < 1.0)
    {
        return 0;
    }
    float closed[3];
    float open[3];
    GetEntPropVector(entity, Prop_Data, "m_vecPosition1", closed);
    GetEntPropVector(entity, Prop_Data, "m_vecPosition2", open);
    bool close = GetVectorDistance(want.origin, closed) <= GetVectorDistance(want.origin, open);
    AcceptEntityInput(entity, close ? "Close" : "Open");
    return 1;
}

bool IsAotPlayerNear(int entity)
{
    float middle[3];
    float at[3];
    GetAotEntityCenter(entity, middle);
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        GetClientAbsOrigin(client, at);
        if (GetVectorDistance(at, middle) < AOT_PUTBACK_DOOR_RANGE)
        {
            return true;
        }
    }
    return false;
}

void ResetAotCounters()
{
    AotKeptKey kept;
    for (int row = 0; row < g_AotKeptKeys.Length; row++)
    {
        g_AotKeptKeys.GetArray(row, kept);
        if (!StrEqual(kept.key, "startvalue", false))
        {
            continue;
        }
        int index = g_AotThings.FindValue(kept.hammer, AotThingState::hammer);
        int counter = index != -1 ? EntRefToEntIndex(g_AotThings.Get(index, AotThingState::ref)) : INVALID_ENT_REFERENCE;
        if (counter != INVALID_ENT_REFERENCE)
        {
            SetVariantFloat(StringToFloat(kept.value));
            AcceptEntityInput(counter, "SetValueNoFire");
        }
    }
}

// ---- Flags and scores ----------------------------------------------------------------

// The map's own flags (RED's intelligence, the Australium) that are not at
// home. Not the marker, nor what Player Destruction drops: neither is the
// map's.
int PutAotFlagsBack()
{
    int home;
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        // One held at home (home_flag.inc) is home, and a silent reset would leave
        // it below the floor of ctf_crasher.
        if (flag == GetAotMarker() || GetEntProp(flag, Prop_Data, "m_iHammerID") == 0 || GetEntProp(flag, Prop_Send, "m_nFlagStatus") == 0
            || (GetEntProp(flag, Prop_Send, "m_nType") != 0 && IsAotIntelHeldHome(flag)))
        {
            continue;
        }
        AcceptEntityInput(flag, "ForceDrop");
        AcceptEntityInput(flag, "ForceResetSilent");
        home++;
    }
    return home;
}

// The next wave zeroes the attackers' score too; this is for the HUD between
// the waves.
void PutAotScoresBack()
{
    ResetAotFlagCaptures();
    int side = GetAotAttackSide();
    int logic = FindAotPdLogic();
    if (logic != -1)
    {
        SetAotPdScore(logic, side, 0);
    }
    logic = FindAotRdLogic();
    if (logic != -1)
    {
        SetAotRdScore(logic, side, 0);
    }
}

// ---- Outputs and gates ---------------------------------------------------------------

int PutAotOutputsBack()
{
    int added;
    AotOnceOutput once;
    for (int row = 0; row < g_AotOnceOutputs.Length; row++)
    {
        g_AotOnceOutputs.GetArray(row, once);
        if (!once.used)
        {
            continue;
        }
        g_AotOnceOutputs.Set(row, false, AotOnceOutput::used);
        int index = g_AotThings.FindValue(once.hammer, AotThingState::hammer);
        int entity = index != -1 ? EntRefToEntIndex(g_AotThings.Get(index, AotThingState::ref)) : INVALID_ENT_REFERENCE;
        if (entity != INVALID_ENT_REFERENCE)
        {
            // The map's own text: TF2 adds it to the output again.
            DispatchKeyValue(entity, once.output, once.value);
            added++;
        }
    }
    return added;
}

// The gates are closed (they are doors like any other): the timers are in
// their setup again, so the next wave opens them.
void CloseAotSetupTimers()
{
    for (int slot = 0; slot < AOT_MAX_SETUP_TIMERS; slot++)
    {
        g_AotEndedSetupTimers[slot] = INVALID_ENT_REFERENCE;
    }
    int timer = -1;
    while ((timer = FindEntityByClassname(timer, "team_round_timer")) != -1)
    {
        if (GetEntProp(timer, Prop_Data, "m_iHammerID") != 0 && GetEntProp(timer, Prop_Send, "m_nSetupTimeLength") > 0 && GetEntProp(timer, Prop_Send, "m_bIsDisabled"))
        {
            // The setup state first, so the round time after it is the full
            // one; RoundSpawn then sets the state and its think as a round
            // start does.
            SetEntProp(timer, Prop_Send, "m_nState", AOT_TIMER_SETUP);
            AcceptEntityInput(timer, "RoundSpawn");
        }
    }
}
