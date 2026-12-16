// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PUTBACK_RECORD_INCLUDED
    #endinput
#endif
#define _AOT_PUTBACK_RECORD_INCLUDED

// AOT: a payload map as its round started, so a won wave can put it back
// without a round restart (putback.inc).
// Two things are lost while a cart rolls: the state of what its checkpoints
// switch (doors, spawn rooms, points, triggers), and the outputs that switch
// them. An output a map lets fire only once is taken off its entity after its
// last use (CBaseEntityOutput::FireOutput), and an entity a map kills is gone.
//   - From the map's entity list, before the entities exist: every output that
//     may fire a fixed number of times, and all keys of every entity the map
//     may remove (a target of Kill or Break, a trigger_once, a relay that
//     removes itself).
//   - A few seconds after each round start: what state each of the map's own
//     entities is in. From then on AOT notes which of those outputs fired.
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
float g_AotRecordAt;
float g_AotRecordProgress;
// Each team's respawn wave time: maps change them at their checkpoints.
float g_AotRecordWaveTimes[4];

void ResetAotRecord()
{
    delete g_AotOnceOutputs;
    delete g_AotKeptKeys;
    delete g_AotThings;
    delete g_AotTriggerDoors;
    g_AotRecordAt = 0.0;
}

// ---- The map's entity list ---------------------------------------------------------

// The fields of an output's value ("target,input,parameter,delay,uses"; newer
// maps part them with an escape character). False for any other key.
bool SplitAotOutput(const char[] value, char[] target, int targetSize, char[] input, int inputSize, int &uses)
{
    int part = FindCharInString(value, '\x1b') != -1 ? '\x1b' : ',';
    int seen;
    int first = -1;
    int second = -1;
    int last = -1;
    for (int index = 0; value[index] != '\0'; index++)
    {
        if (value[index] == part)
        {
            first = seen == 0 ? index : first;
            second = seen == 1 ? index : second;
            last = index;
            seen++;
        }
    }
    if (seen < 4)
    {
        return false;
    }
    strcopy(target, first + 1 < targetSize ? first + 1 : targetSize, value);
    int length = second - first;
    strcopy(input, length < inputSize ? length : inputSize, value[first + 1]);
    uses = StringToInt(value[last + 1]);
    return true;
}

bool IsAotKillInput(const char[] input)
{
    return StrEqual(input, "Kill", false) || StrEqual(input, "KillHierarchy", false) || StrEqual(input, "Break", false);
}

// At OnMapInit, after AOT's own changes to the list.
void ReadAotPutBackMap()
{
    ResetAotRecord();
    if (!g_AotPlanned || IsAotMvmMap() || !HasAotLumpClass("team_train_watcher"))
    {
        return;
    }
    for (int map = 0; map < sizeof(g_AotRestartMaps); map++)
    {
        if (StrEqual(g_AotMap, g_AotRestartMaps[map], false))
        {
            return;
        }
    }
    g_AotOnceOutputs = new ArrayList(sizeof(AotOnceOutput));
    g_AotKeptKeys = new ArrayList(sizeof(AotKeptKey));
    g_AotTriggerDoors = new StringMap();
    StringMap killed = new StringMap();
    ReadAotPutBackOutputs(killed);
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        KeepAotKillable(entry, killed);
        delete entry;
    }
    delete killed;
}

bool HasAotLumpClass(const char[] wanted)
{
    char classname[64];
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        delete entry;
        if (StrEqual(classname, wanted, false))
        {
            return true;
        }
    }
    return false;
}

void ReadAotPutBackOutputs(StringMap killed)
{
    char classname[64];
    char hammer[16];
    char target[128];
    char input[64];
    AotOnceOutput once;
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        GetAotLumpKey(entry, "classname", classname, sizeof(classname));
        GetAotLumpKey(entry, "hammerid", hammer, sizeof(hammer));
        bool trigger = StrContains(classname, "trigger_", false) == 0;
        for (int key = 0; key < entry.Length; key++)
        {
            int uses;
            entry.Get(key, once.output, sizeof(once.output), once.value, sizeof(once.value));
            if (!SplitAotOutput(once.value, target, sizeof(target), input, sizeof(input), uses))
            {
                continue;
            }
            if (IsAotKillInput(input))
            {
                killed.SetValue(target, true);
            }
            if (trigger && StrEqual(input, "Open", false))
            {
                g_AotTriggerDoors.SetValue(target, true);
            }
            if (uses > 0 && hammer[0] != '\0')
            {
                once.hammer = StringToInt(hammer);
                once.used = false;
                g_AotOnceOutputs.PushArray(once);
            }
        }
        delete entry;
    }
}

// The counters' start values are kept too: TF2 has no way to ask for them.
void KeepAotKillable(EntityLumpEntry entry, StringMap killed)
{
    char classname[64];
    char name[128];
    char value[16];
    bool kept;
    GetAotLumpKey(entry, "classname", classname, sizeof(classname));
    GetAotLumpKey(entry, "targetname", name, sizeof(name));
    GetAotLumpKey(entry, "hammerid", value, sizeof(value));
    int hammer = StringToInt(value);
    if (hammer == 0 || !IsAotRecordedClass(classname))
    {
        return;
    }
    if (name[0] != '\0' && IsAotNameListed(killed, name))
    {
        kept = true;
    }
    else if (StrEqual(classname, "trigger_once") || StrEqual(classname, "func_breakable") || StrEqual(classname, "math_counter"))
    {
        kept = true;
    }
    else if (StrEqual(classname, "logic_relay"))
    {
        // SF_REMOVE_ON_FIRE.
        GetAotLumpKey(entry, "spawnflags", value, sizeof(value));
        kept = (StringToInt(value) & 1) != 0;
    }
    else if (StrEqual(classname, "trigger_multiple"))
    {
        // It removes itself after one touch.
        GetAotLumpKey(entry, "wait", value, sizeof(value));
        kept = StringToInt(value) < 0;
    }
    if (!kept)
    {
        return;
    }
    AotKeptKey row;
    row.hammer = hammer;
    for (int key = 0; key < entry.Length; key++)
    {
        entry.Get(key, row.key, sizeof(row.key), row.value, sizeof(row.value));
        g_AotKeptKeys.PushArray(row);
    }
}

// A map may name a group ("gate_*").
bool IsAotNameListed(StringMap names, const char[] name)
{
    bool listed;
    if (names.GetValue(name, listed))
    {
        return true;
    }
    StringMapSnapshot all = names.Snapshot();
    char entry[128];
    for (int index = 0; index < all.Length && !listed; index++)
    {
        all.GetKey(index, entry, sizeof(entry));
        int star = FindCharInString(entry, '*');
        listed = star > 0 && strncmp(entry, name, star, false) == 0;
    }
    delete all;
    return listed;
}

// ---- The state at the round start ------------------------------------------------

// What a cart's checkpoints can switch. Not the round wins:
// AOT runs those itself (map_rules.inc).
bool IsAotRecordedClass(const char[] classname)
{
    static const char starts[][] = { "func_", "trigger_", "logic_", "team_control_point", "team_train_watcher", "team_round_timer", "prop_dynamic", "info_player_teamspawn", "info_particle_system", "path_track", "filter_", "math_counter", "item_healthkit", "item_ammopack" };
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
        if (!IsAotThing(entity) || !GetEntityClassname(entity, classname, sizeof(classname)) || !IsAotRecordedClass(classname))
        {
            continue;
        }
        int hammer = GetEntProp(entity, Prop_Data, "m_iHammerID");
        if (hammer == 0 || (StrEqual(classname, "info_player_teamspawn") && !IsAotMapOwnSpawn(entity)))
        {
            continue;
        }
        ReadAotThing(entity, state);
        GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
        state.automatic = name[0] != '\0' && strncmp(classname, "func_door", 9) == 0 && IsAotNameListed(g_AotTriggerDoors, name);
        g_AotThings.PushArray(state);
        WatchAotOnceOutputs(entity, hammer);
    }
    g_AotRecordProgress = GetAotCartProgress();
    for (int team = view_as<int>(TFTeam_Red); team <= view_as<int>(TFTeam_Blue); team++)
    {
        g_AotRecordWaveTimes[team] = GameRules_GetPropFloat("m_TeamRespawnWaveTimes", team);
    }
    AotTrace("aot_putback_record", "things=%d outputs=%d keys=%d", g_AotThings.Length, g_AotOnceOutputs.Length, g_AotKeptKeys.Length);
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
        GetEntPropString(entity, Prop_Data, "m_iszCapPointName", state.point, sizeof(state.point));
    }
    GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", state.origin);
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
