// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PUTBACK_RECORD_INCLUDED
    #endinput
#endif
#define _AOT_PUTBACK_RECORD_INCLUDED

// AOT: a map as its round started, so a won wave can put it back
// without a round restart (putback.inc).
// Two things are lost while a wave is played: the state of what a cart's
// checkpoints, a captured point or a delivery switch (doors, spawn rooms, points, triggers), and the outputs that switch
// them. An output a map lets fire only once is taken off its entity after its
// last use (CBaseEntityOutput::FireOutput), and an entity a map kills is gone.
//   - From the map's entity list, before the entities exist: the outputs and
//     the keys of what the map may remove (putback_lump.inc).
//   - A few seconds after each round start: what state each of the map's own
//     entities is in. From then on AOT notes which of those outputs fired.
//   - When the first wave of the round begins: their state once more. A map
//     can take longer to set itself up (Breadspace opens BLU's spawn doors
//     after 5 seconds). BLU's gates stay noted as shut while humans attack:
//     AOT opens them as that wave begins, and shuts them between waves
//     (blu_gates.inc). Noted as open, the put back opened cp_gravelpit_snowy's
//     again after AOT had shut them.
// Included from aot.sp.

#define AOT_PUTBACK_VALUE 256
// The map's round start relays are done by then.
#define AOT_PUTBACK_RECORD_DELAY 3.0
// "This entity has no such state."
#define AOT_NO_STATE -999
// SF_PATH_DISABLED and SF_PATH_ALTERNATE in the SDK's trains.h.
#define AOT_PATH_FLAGS 0x8001
// FSOLID_NOT_SOLID and EF_NODRAW in the SDK's const.h.
#define AOT_NOT_SOLID 0x0004
#define AOT_NODRAW 0x0020

// An output with a fixed number of uses: value is the map's own text.
enum struct AotOnceOutput
{
    int hammer;
    char output[48];
    char value[AOT_PUTBACK_VALUE];
    bool used;
}

// A key of an entity the map may remove.
enum struct AotKeptKey
{
    int hammer;
    char key[64];
    char value[AOT_PUTBACK_VALUE];
}

enum struct AotThingState
{
    int ref;
    int hammer;
    char classname[48];
    int disabled;
    int team;
    int toggle;
    int locked;
    int hidden;
    int ghost;
    int sequence;
    int skin;
    int active;
    int path;
    int input;
    char point[64];
    float origin[3];
    float angles[3];
    // A door a trigger opens for whoever stands there.
    bool automatic;
}

// Maps that keep the round restart: on pl_frontier_final the cart and the
// first point move on again when the next wave begins (#52's host check).
char g_AotRestartMaps[][] = {"pl_frontier_final"};

ArrayList g_AotOnceOutputs;
ArrayList g_AotKeptKeys;
ArrayList g_AotThings;
// The names of the doors the map's triggers open.
StringMap g_AotTriggerDoors;
// The names of the doors that open again by themselves each time they shut
// (rd_asteroid's vault doors): they never stand still, so nothing to put back.
StringMap g_AotCyclingDoors;
float g_AotRecordAt;
float g_AotRecordProgress;
// Each team's respawn wave time: maps change them at their checkpoints.
float g_AotRecordWaveTimes[4];

#include "putback_lump.inc"

void ResetAotRecord()
{
    delete g_AotOnceOutputs;
    delete g_AotKeptKeys;
    delete g_AotThings;
    delete g_AotTriggerDoors;
    delete g_AotCyclingDoors;
    g_AotRecordAt = 0.0;
}

// ---- The state at the round start ------------------------------------------------

// What an objective can switch. Not the round wins:
// AOT runs those itself (map_rules.inc).
bool IsAotRecordedClass(const char[] classname)
{
    static const char starts[][] = { "func_", "trigger_", "logic_", "tf_logic_", "passtime_logic", "item_teamflag", "team_control_point", "team_train_watcher", "team_round_timer", "prop_dynamic", "info_player_teamspawn", "info_particle_system", "path_track", "filter_", "math_counter", "item_healthkit", "item_ammopack" };
    for (int index = 0; index < sizeof(starts); index++)
    {
        if (strncmp(classname, starts[index], strlen(starts[index]), false) == 0)
        {
            return true;
        }
    }
    return false;
}

// What a map blows up with its cart, and what else it kills by name. Recorded
// only when its keys are kept.
bool IsAotCartPart(const char[] classname)
{
    static const char starts[][] = { "phys_constraint", "prop_physics", "env_spark", "env_sprite", "light_dynamic", "ambient_generic", "dispenser_touch_trigger", "mapobj_cart_dispenser" };
    for (int index = 0; index < sizeof(starts); index++)
    {
        if (strncmp(classname, starts[index], strlen(starts[index]), false) == 0)
        {
            return true;
        }
    }
    return false;
}

void TickAotRecord()
{
    if (g_AotRecordAt > 0.0 && GetGameTime() >= g_AotRecordAt)
    {
        RecordAotMap();
    }
}

void RecordAotMap()
{
    g_AotRecordAt = 0.0;
    if (g_AotOnceOutputs == null || !AreAotMapRulesWanted())
    {
        return;
    }
    delete g_AotThings;
    g_AotThings = new ArrayList(sizeof(AotThingState));
    AotThingState state;
    char classname[64];
    char name[128];
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "*")) != -1)
    {
        if (!IsAotThing(entity) || !GetEntityClassname(entity, classname, sizeof(classname)))
        {
            continue;
        }
        int hammer = GetEntProp(entity, Prop_Data, "m_iHammerID");
        if (!IsAotRecordedClass(classname) && (!IsAotCartPart(classname) || FindAotRow(g_AotKeptKeys, hammer, 0) == -1))
        {
            continue;
        }
        if (hammer == 0 || (StrEqual(classname, "info_player_teamspawn") && !IsAotMapOwnSpawn(entity)))
        {
            continue;
        }
        ReadAotThing(entity, state);
        GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
        state.automatic = name[0] != '\0' && strncmp(classname, "func_door", 9) == 0 && IsAotNameListed(g_AotTriggerDoors, name);
        if (state.toggle != AOT_NO_STATE && IsAotNameListed(g_AotCyclingDoors, name))
        {
            state.toggle = AOT_NO_STATE;
        }
        g_AotThings.PushArray(state);
        WatchAotOnceOutputs(entity, hammer);
    }
    g_AotRecordProgress = GetAotCartProgress();
    for (int team = view_as<int>(TFTeam_Red); team <= view_as<int>(TFTeam_Blue); team++)
    {
        g_AotRecordWaveTimes[team] = GameRules_GetPropFloat("m_TeamRespawnWaveTimes", team);
    }
    RecordAotWatcherTrains();
    AotTrace("aot_putback_record", "things=%d outputs=%d keys=%d", g_AotThings.Length, g_AotOnceOutputs.Length, g_AotKeptKeys.Length);
}

// Just before the round's first wave. Not the doors a trigger opens: somebody
// may stand at one.
void RefreshAotRecord()
{
    AotThingState was;
    AotThingState now;
    int changed;
    bool gatesHeld = g_CvarAotBluSpawnHold.BoolValue && IsAotBluAttack();
    for (int index = 0; index < g_AotThings.Length; index++)
    {
        g_AotThings.GetArray(index, was);
        int entity = EntRefToEntIndex(was.ref);
        if (entity == INVALID_ENT_REFERENCE)
        {
            continue;
        }
        ReadAotThing(entity, now);
        now.automatic = was.automatic;
        if (was.automatic || was.toggle == AOT_NO_STATE)
        {
            now.toggle = was.toggle;
        }
        else if (gatesHeld && IsAotBluGate(entity))
        {
            now.toggle = AOT_BLU_GATE_CLOSED;
        }
        changed += now.disabled != was.disabled || now.toggle != was.toggle || now.team != was.team ? 1 : 0;
        g_AotThings.SetArray(index, now);
    }
    g_AotRecordProgress = GetAotCartProgress();
    RecordAotWatcherTrains();
    AotTrace("aot_putback_refresh", "things=%d changed=%d", g_AotThings.Length, changed);
}

// The respawn wave times of the round start, then AOT's own BLU time, as a
// round start sets it (blu_spawn.inc).
void PutAotWaveTimesBack()
{
    for (int team = view_as<int>(TFTeam_Red); team <= view_as<int>(TFTeam_Blue); team++)
    {
        GameRules_SetPropFloat("m_TeamRespawnWaveTimes", g_AotRecordWaveTimes[team], team, true);
    }
    ApplyAotBluRespawnTime();
}

int ReadAotState(int entity, const char[] prop)
{
    return HasEntProp(entity, Prop_Data, prop) ? GetEntProp(entity, Prop_Data, prop) : AOT_NO_STATE;
}

void ReadAotThing(int entity, AotThingState state)
{
    state.ref = AotEntRef(entity);
    state.hammer = GetEntProp(entity, Prop_Data, "m_iHammerID");
    GetEntityClassname(entity, state.classname, sizeof(state.classname));
    bool prop = strncmp(state.classname, "prop_dynamic", 12) == 0;
    bool brush = StrEqual(state.classname, "func_brush");
    state.disabled = ReadAotState(entity, brush ? "m_iDisabled" : "m_bDisabled");
    // A flag's is only a networked one.
    if (StrEqual(state.classname, "item_teamflag"))
    {
        state.disabled = GetEntProp(entity, Prop_Send, "m_bDisabled");
    }
    state.team = ReadAotState(entity, "m_iTeamNum");
    state.toggle = strncmp(state.classname, "func_door", 9) == 0 ? ReadAotState(entity, "m_toggle_state") : AOT_NO_STATE;
    state.locked = ReadAotState(entity, "m_bLocked");
    state.hidden = prop ? GetEntProp(entity, Prop_Data, "m_fEffects") & AOT_NODRAW : AOT_NO_STATE;
    state.ghost = prop ? GetEntProp(entity, Prop_Data, "m_usSolidFlags") & AOT_NOT_SOLID : AOT_NO_STATE;
    state.sequence = prop ? ReadAotState(entity, "m_nSequence") : AOT_NO_STATE;
    state.skin = prop ? ReadAotState(entity, "m_nSkin") : AOT_NO_STATE;
    state.active = ReadAotState(entity, "m_bActive");
    state.path = StrEqual(state.classname, "path_track") ? GetEntProp(entity, Prop_Data, "m_spawnflags") & AOT_PATH_FLAGS : AOT_NO_STATE;
    state.input = StrEqual(state.classname, "logic_branch") ? ReadAotState(entity, "m_bInValue") : AOT_NO_STATE;
    state.point[0] = '\0';
    if (StrEqual(state.classname, "trigger_capture_area"))
    {
        GetAotAreaPoint(entity, state.point, sizeof(state.point));
    }
    GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", state.origin);
    GetEntPropVector(entity, Prop_Data, "m_angAbsRotation", state.angles);
}

// The name of the point this area captures now, or empty. After a map's own
// SetControlPoint the area's m_iszCapPointName is the input's text, which TF2
// does not keep: it reads as anything later. Hightower sends one at its round
// start, AOT sent that text back, and the area lost its point and counted
// nobody in wave 2. So the name comes from the point the area holds
// (m_hPoint, which has no name of its own in the data map): CTriggerAreaCapture
// has it, and a bool, right before that text.
void GetAotAreaPoint(int area, char[] name, int maxlen)
{
    int at = FindDataMapInfo(area, "m_iszCapPointName");
    int point = at > 8 ? GetEntDataEnt2(area, at - 8) : -1;
    char classname[32];
    name[0] = '\0';
    if (point > MaxClients && IsValidEntity(point) && GetEntityClassname(point, classname, sizeof(classname)) && StrEqual(classname, "team_control_point"))
    {
        GetEntPropString(point, Prop_Data, "m_iName", name, maxlen);
    }
}

// The same; for an area that holds no point yet, the name the map gave it.
void FindAotAreaPoint(int area, char[] name, int maxlen)
{
    GetAotAreaPoint(area, name, maxlen);
    if (name[0] == '\0')
    {
        GetEntPropString(area, Prop_Data, "m_iszCapPointName", name, maxlen);
    }
}

// ---- The outputs --------------------------------------------------------------------

void WatchAotOnceOutputs(int entity, int hammer)
{
    AotOnceOutput once;
    char last[48];
    int index = -1;
    while ((index = FindAotRow(g_AotOnceOutputs, hammer, index + 1)) != -1)
    {
        g_AotOnceOutputs.GetArray(index, once);
        g_AotOnceOutputs.Set(index, false, AotOnceOutput::used);
        if (!StrEqual(last, once.output))
        {
            HookSingleEntityOutput(entity, once.output, OnAotOnceOutput);
            strcopy(last, sizeof(last), once.output);
        }
    }
}

// The next row of this entity, in a list that starts with its Hammer ID.
int FindAotRow(ArrayList list, int hammer, int start)
{
    for (int index = start; index < list.Length; index++)
    {
        if (list.Get(index, 0) == hammer)
        {
            return index;
        }
    }
    return -1;
}

public void OnAotOnceOutput(const char[] output, int caller, int activator, float delay)
{
    if (g_AotOnceOutputs == null || !IsAotThing(caller))
    {
        return;
    }
    AotOnceOutput once;
    int hammer = GetEntProp(caller, Prop_Data, "m_iHammerID");
    int index = -1;
    while ((index = FindAotRow(g_AotOnceOutputs, hammer, index + 1)) != -1)
    {
        g_AotOnceOutputs.GetArray(index, once);
        if (StrEqual(once.output, output, false))
        {
            g_AotOnceOutputs.Set(index, true, AotOnceOutput::used);
        }
    }
}
