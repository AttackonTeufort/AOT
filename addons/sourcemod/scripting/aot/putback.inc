// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PUTBACK_INCLUDED
    #endinput
#endif
#define _AOT_PUTBACK_INCLUDED

// AOT: a payload map put back to the start of its round, between waves and
// without a round restart (putback_record.inc has what it looked like then):
//   - the cart goes to the first node of its track, with TF2's own
//     TeleportToPathTrack, and stops;
//   - every control point goes back to its owner at the round start with
//     SetOwner (TF2 lets points change owner at any time in MvM; the point's
//     Reset is no input), and its capture area reads it at the next touch;
//   - what the map removed is made again from the map's own keys;
//   - doors, spawn rooms, triggers, props and paths that are in another state
//     are switched back with their own inputs;
//   - each output that fired for the last time gets its uses back;
//   - the watcher reads the track again (RoundActivate), for the HUD;
//   - the setup gates are closed again, and open at the next wave
//     (setup_gates.inc).
// A map's relays may still be waiting (Goldrush's last one takes 15 seconds),
// so all of it is looked at again twice. When the cart or a point is not back
// the round restarts as before, and the log says why.
// Included from aot.sp.

#define AOT_PUTBACK_CHECK_DELAY 1.5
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
    if (!PutAotCartsBack(why, maxlen))
    {
        return false;
    }
    int points = PutAotPointsBack();
    int made = RemakeAotThings();
    int things = PutAotThingsBack();
    int outputs = PutAotOutputsBack();
    CloseAotSetupTimers();
    PutAotWaveTimesBack();
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        AcceptEntityInput(watcher, "RoundActivate");
    }
    ReplanAotTankRoute();
    AotTrace("aot_putback", "points=%d made=%d things=%d outputs=%d", points, made, things, outputs);
    return true;
}

// A later look: what the map's waiting relays switched since. True when the
// cart and the points are at their start.
bool CheckAotMapBack(char[] why, int maxlen)
{
    int made = RemakeAotThings();
    int things = PutAotThingsBack();
    int outputs = PutAotOutputsBack();
    if (made + things + outputs > 0)
    {
        AotTrace("aot_putback_again", "made=%d things=%d outputs=%d", made, things, outputs);
    }
    return CheckAotCartsBack(why, maxlen);
}

// AOT_NO_STATE when the entity was not there at the round start.
int GetAotRecordedState(int entity, int field)
{
    int index = g_AotThings.FindValue(AotEntRef(entity), AotThingState::ref);
    return index != -1 ? g_AotThings.Get(index, field) : AOT_NO_STATE;
}

// ---- What the map removed ------------------------------------------------------------

int RemakeAotThings()
{
    int made;
    AotThingState state;
    for (int index = 0; index < g_AotThings.Length; index++)
    {
        g_AotThings.GetArray(index, state);
        if (EntRefToEntIndex(state.ref) != INVALID_ENT_REFERENCE)
        {
            continue;
        }
        int entity = MakeAotKeptThing(state.hammer, state.classname);
        if (entity == -1)
        {
            // Not from this map's list, or AOT did not expect it to go.
            LogMessage("AOT: %s removed its %s %d in the wave, and AOT cannot make it again", g_AotMap, state.classname, state.hammer);
            g_AotThings.Erase(index--);
            continue;
        }
        g_AotThings.Set(index, AotEntRef(entity), AotThingState::ref);
        WatchAotOnceOutputs(entity, state.hammer);
        made++;
    }
    return made;
}

int MakeAotKeptThing(int hammer, const char[] classname)
{
    int row = FindAotRow(g_AotKeptKeys, hammer, 0);
    int entity = row != -1 ? CreateEntityByName(classname) : -1;
    if (entity == -1)
    {
        return -1;
    }
    AotKeptKey kept;
    char parent[128];
    for (; row != -1; row = FindAotRow(g_AotKeptKeys, hammer, row + 1))
    {
        g_AotKeptKeys.GetArray(row, kept);
        if (StrEqual(kept.key, "parentname", false))
        {
            strcopy(parent, sizeof(parent), kept.value);
        }
        else if (!StrEqual(kept.key, "classname", false))
        {
            DispatchKeyValue(entity, kept.key, kept.value);
        }
    }
    if (!DispatchSpawn(entity))
    {
        RemoveEntity(entity);
        return -1;
    }
    ActivateEntity(entity);
    if (parent[0] != '\0')
    {
        SetVariantString(parent);
        AcceptEntityInput(entity, "SetParent");
    }
    return entity;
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
    if (want.disabled != now.disabled)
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
    if (!StrEqual(want.point, now.point, false))
    {
        SetVariantString(want.point);
        AcceptEntityInput(entity, "SetControlPoint");
        changes++;
    }
    if (prop)
    {
        changes += PutAotPropBack(entity, want, now);
    }
    return changes + PutAotDoorBack(entity, want, now);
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
    AcceptEntityInput(entity, close ? "Close" : "Open");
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
    float mins[3];
    float maxs[3];
    float at[3];
    GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", middle);
    GetEntPropVector(entity, Prop_Data, "m_vecMins", mins);
    GetEntPropVector(entity, Prop_Data, "m_vecMaxs", maxs);
    for (int axis = 0; axis < 3; axis++)
    {
        middle[axis] += (mins[axis] + maxs[axis]) * 0.5;
    }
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
