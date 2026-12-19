// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// aot_blu_test.sp: BLU's setup gates (#78). An attack/defend map keeps BLU
// behind gates until its round timer's setup is over: the doors that the
// timer's OnSetupFinished output opens, itself or through logic_relays, read
// from the map's entity list at OnMapInit (pl_upward's game_timer opens six).
// The test counts how many of them are open or opening.
// Included from aot_blu_test.sp.

#define GATE_MAX_STEPS 64
#define GATE_NAME 128

// A logic_relay's targets by its name: "<target>\x01<input>\x02...".
StringMap g_GateRelays;
// The doors the setup end opens (a name may end in a *).
ArrayList g_GateNames;
ArrayList g_GateSeeds;

public void OnMapInit(const char[] mapName)
{
    delete g_GateRelays;
    delete g_GateNames;
    delete g_GateSeeds;
    g_GateRelays = new StringMap();
    g_GateNames = new ArrayList(ByteCountToCells(GATE_NAME));
    g_GateSeeds = new ArrayList(ByteCountToCells(GATE_NAME * 2));
    char classname[64];
    char name[GATE_NAME];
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
            NoteGateOutputs(entry, "OnSetupFinished", g_GateSeeds, "");
        }
        else if (StrEqual(classname, "logic_relay", false) && name[0] != '\0')
        {
            NoteGateOutputs(entry, "OnTrigger", null, name);
        }
        delete entry;
    }
    FollowGateSeeds();
    delete g_GateSeeds;
}

// The entry's outputs of this name, as "<target>\x01<input>": into the list,
// or else onto the relay's line.
void NoteGateOutputs(EntityLumpEntry entry, const char[] output, ArrayList list, const char[] relay)
{
    char key[64];
    char value[256];
    char fields[5][GATE_NAME];
    char pair[GATE_NAME * 2];
    char line[1024];
    for (int slot = 0; slot < entry.Length; slot++)
    {
        entry.Get(slot, key, sizeof(key), value, sizeof(value));
        if (!StrEqual(key, output, false)
            || ExplodeString(value, FindCharInString(value, '\x1b') != -1 ? "\x1b" : ",", fields, sizeof(fields), sizeof(fields[]), true) < 2)
        {
            continue;
        }
        Format(pair, sizeof(pair), "%s\x01%s", fields[0], fields[1]);
        if (list != null)
        {
            list.PushString(pair);
            continue;
        }
        line[0] = '\0';
        g_GateRelays.GetString(relay, line, sizeof(line));
        Format(line, sizeof(line), "%s%s\x02", line, pair);
        g_GateRelays.SetString(relay, line);
    }
}

// From the timers through the relays they trigger, to what gets an Open.
void FollowGateSeeds()
{
    char pair[GATE_NAME * 2];
    char parts[2][GATE_NAME];
    char line[1024];
    char next[16][GATE_NAME * 2];
    for (int step = 0; step < g_GateSeeds.Length && step < GATE_MAX_STEPS; step++)
    {
        g_GateSeeds.GetString(step, pair, sizeof(pair));
        if (ExplodeString(pair, "\x01", parts, sizeof(parts), sizeof(parts[])) != 2)
        {
            continue;
        }
        if (StrEqual(parts[1], "Open", false))
        {
            if (g_GateNames.FindString(parts[0]) == -1)
            {
                g_GateNames.PushString(parts[0]);
            }
        }
        else if (StrEqual(parts[1], "Trigger", false) && g_GateRelays.GetString(parts[0], line, sizeof(line)))
        {
            int count = ExplodeString(line, "\x02", next, sizeof(next), sizeof(next[]));
            for (int index = 0; index < count; index++)
            {
                if (next[index][0] != '\0')
                {
                    g_GateSeeds.PushString(next[index]);
                }
            }
        }
    }
}

bool IsGateName(const char[] name)
{
    char gate[GATE_NAME];
    for (int index = 0; name[0] != '\0' && g_GateNames != null && index < g_GateNames.Length; index++)
    {
        g_GateNames.GetString(index, gate, sizeof(gate));
        int length = strlen(gate);
        if (length > 0 && gate[length - 1] == '*' ? strncmp(name, gate, length - 1, false) == 0 : StrEqual(name, gate, false))
        {
            return true;
        }
    }
    return false;
}

// The map's gate doors now (total), and how many are open or opening.
int CountOpenGates(int &total)
{
    static const char classes[][] = { "func_door", "func_door_rotating" };
    char name[GATE_NAME];
    int open;
    total = 0;
    for (int kind = 0; kind < sizeof(classes); kind++)
    {
        int door = -1;
        while ((door = FindEntityByClassname(door, classes[kind])) != -1)
        {
            GetEntPropString(door, Prop_Data, "m_iName", name, sizeof(name));
            if (!IsGateName(name))
            {
                continue;
            }
            total++;
            // TS_AT_TOP (open) or TS_GOING_UP (opening).
            int state = GetEntProp(door, Prop_Data, "m_toggle_state");
            open += state == 0 || state == 2 ? 1 : 0;
        }
    }
    return open;
}

void GateNameList(char[] names, int maxlen)
{
    char gate[GATE_NAME];
    names[0] = '\0';
    for (int index = 0; g_GateNames != null && index < g_GateNames.Length; index++)
    {
        g_GateNames.GetString(index, gate, sizeof(gate));
        Format(names, maxlen, "%s%s%s", names, index > 0 ? "," : "", gate);
    }
    if (names[0] == '\0')
    {
        strcopy(names, maxlen, "-");
    }
}
