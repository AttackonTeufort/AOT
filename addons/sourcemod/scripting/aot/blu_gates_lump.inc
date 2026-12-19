// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_GATES_LUMP_INCLUDED
    #endinput
#endif
#define _AOT_BLU_GATES_LUMP_INCLUDED

// AOT: which doors are BLU's gates (blu_gates.inc). A gate is a door that the
// end of a round timer's setup opens: the timer's OnSetupFinished output gives
// it the Open input, itself or through the logic_relays it triggers. Read from
// the map's entity list (as AOT's edits left it) the first time it is needed
// on a map. pl_upward's game_timer opens six doors this way.
// Included from blu_gates.inc.

#define AOT_BLU_GATE_NAME 128
// Outputs followed from the timers, through relays, at most.
#define AOT_BLU_GATE_STEPS 64

// The doors' names (a name may end in a *), for the map in g_AotBluGatesMap.
ArrayList g_AotBluGateNames;
char g_AotBluGatesMap[PLATFORM_MAX_PATH];

// The gate names of this map; read once per map.
ArrayList GetAotBluGateNames()
{
    if (g_AotBluGateNames != null && StrEqual(g_AotBluGatesMap, g_AotMap))
    {
        return g_AotBluGateNames;
    }
    delete g_AotBluGateNames;
    strcopy(g_AotBluGatesMap, sizeof(g_AotBluGatesMap), g_AotMap);
    g_AotBluGateNames = new ArrayList(ByteCountToCells(AOT_BLU_GATE_NAME));
    // A relay's targets by its name: "<target>\x01<input>\x02...".
    StringMap relays = new StringMap();
    ArrayList seeds = new ArrayList(ByteCountToCells(AOT_BLU_GATE_NAME * 2));
    char classname[64];
    char name[AOT_BLU_GATE_NAME];
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        if (entry.GetNextKey("classname", classname, sizeof(classname)) == -1)
        {
            classname[0] = '\0';
        }
        if (entry.GetNextKey("targetname", name, sizeof(name)) == -1)
        {
            name[0] = '\0';
        }
        if (StrEqual(classname, "team_round_timer", false))
        {
            NoteAotBluGateOutputs(entry, "OnSetupFinished", seeds, relays, "");
        }
        else if (StrEqual(classname, "logic_relay", false) && name[0] != '\0')
        {
            NoteAotBluGateOutputs(entry, "OnTrigger", null, relays, name);
        }
        delete entry;
    }
    FollowAotBluGateOutputs(seeds, relays);
    delete seeds;
    delete relays;
    return g_AotBluGateNames;
}

// The entry's outputs of this name, as "<target>\x01<input>": onto the seeds,
// or else onto the relay's line.
void NoteAotBluGateOutputs(EntityLumpEntry entry, const char[] output, ArrayList seeds, StringMap relays, const char[] relay)
{
    char key[64];
    char value[256];
    char fields[5][AOT_BLU_GATE_NAME];
    char pair[AOT_BLU_GATE_NAME * 2];
    char line[1024];
    for (int slot = 0; slot < entry.Length; slot++)
    {
        entry.Get(slot, key, sizeof(key), value, sizeof(value));
        // Newer maps separate an output's fields with ESC, older ones with commas.
        if (!StrEqual(key, output, false)
            || ExplodeString(value, FindCharInString(value, '\x1b') != -1 ? "\x1b" : ",", fields, sizeof(fields), sizeof(fields[]), true) < 2)
        {
            continue;
        }
        Format(pair, sizeof(pair), "%s\x01%s", fields[0], fields[1]);
        if (seeds != null)
        {
            seeds.PushString(pair);
            continue;
        }
        line[0] = '\0';
        relays.GetString(relay, line, sizeof(line));
        Format(line, sizeof(line), "%s%s\x02", line, pair);
        relays.SetString(relay, line);
    }
}

// From the timers through the relays they trigger, to what gets an Open.
void FollowAotBluGateOutputs(ArrayList seeds, StringMap relays)
{
    char pair[AOT_BLU_GATE_NAME * 2];
    char parts[2][AOT_BLU_GATE_NAME];
    char line[1024];
    char next[16][AOT_BLU_GATE_NAME * 2];
    for (int step = 0; step < seeds.Length && step < AOT_BLU_GATE_STEPS; step++)
    {
        seeds.GetString(step, pair, sizeof(pair));
        if (ExplodeString(pair, "\x01", parts, sizeof(parts), sizeof(parts[])) != 2)
        {
            continue;
        }
        if (StrEqual(parts[1], "Open", false))
        {
            if (g_AotBluGateNames.FindString(parts[0]) == -1)
            {
                g_AotBluGateNames.PushString(parts[0]);
            }
        }
        else if (StrEqual(parts[1], "Trigger", false) && relays.GetString(parts[0], line, sizeof(line)))
        {
            int count = ExplodeString(line, "\x02", next, sizeof(next), sizeof(next[]));
            for (int index = 0; index < count; index++)
            {
                if (next[index][0] != '\0')
                {
                    seeds.PushString(next[index]);
                }
            }
        }
    }
}

// A door of BLU's gates: func_door or func_door_rotating with a gate's name.
bool IsAotBluGate(int door)
{
    char classname[32];
    GetEntityClassname(door, classname, sizeof(classname));
    if (!StrEqual(classname, "func_door") && !StrEqual(classname, "func_door_rotating"))
    {
        return false;
    }
    char name[AOT_BLU_GATE_NAME];
    GetEntPropString(door, Prop_Data, "m_iName", name, sizeof(name));
    ArrayList gates = GetAotBluGateNames();
    char gate[AOT_BLU_GATE_NAME];
    for (int index = 0; name[0] != '\0' && index < gates.Length; index++)
    {
        gates.GetString(index, gate, sizeof(gate));
        int length = strlen(gate);
        if (length > 0 && gate[length - 1] == '*' ? strncmp(name, gate, length - 1, false) == 0 : StrEqual(name, gate, false))
        {
            return true;
        }
    }
    return false;
}
