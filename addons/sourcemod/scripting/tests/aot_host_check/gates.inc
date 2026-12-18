// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_GATES_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_GATES_INCLUDED

// The AOT host check with the humans attacking as BLU: BLU's setup gates
// (AOT's blu_gates.inc). An attack/defend map keeps BLU behind gates until
// its round timer's setup is over: the doors that the timer's OnSetupFinished
// output opens, itself or through logic_relays, by the map's entity list
// (pl_upward's game_timer opens six). In Mann vs. Machine the time between
// waves is that setup, so the gates must stay shut while a wave waits and
// open once it runs. Each wave start prints:
//   [HOSTCHECK] GATES map=<map> wave=<n> gates=<gate doors on the map>
//               looks=<seconds looked at between waves>
//               open_between=<most gates open at once in those seconds>
//               open_at_start=<gates open as the wave began>
//               open_after=<gates open GATE_AFTER seconds into the wave>
//               names=<the gates' names>
// Before the first wave the look starts with the round, before a later one
// GATE_AFTER_END seconds after the last wave ended (a won or lost wave
// restarts the round). Only with the humans attacking (attack.inc). Read
// from doors.inc, which reads the entity list.

#define GATE_AFTER 6.0
#define GATE_AFTER_END 4.0
#define GATE_FROM_START 1.0
#define GATE_MAX_STEPS 64
#define GATE_NAME 128

// A logic_relay's targets by its name: "<target>\x01<input>\x02...".
StringMap g_GateRelays;
// The doors the setup end opens (a name may end in a *).
ArrayList g_GateNames;
// The timers' OnSetupFinished targets, while the list is read.
ArrayList g_GateSeeds;
bool g_GateHooked;
bool g_GateTicking;
int g_GateWave;
bool g_GateLooking;
float g_GateLookFrom;
int g_GateLooks;
int g_GateOpenBetween;
int g_GateOpenAtStart;

// From doors.inc's OnMapInit.
void ReadSetupGates()
{
    delete g_GateRelays;
    delete g_GateNames;
    delete g_GateSeeds;
    g_GateRelays = new StringMap();
    g_GateNames = new ArrayList(ByteCountToCells(GATE_NAME));
    g_GateSeeds = new ArrayList(ByteCountToCells(GATE_NAME * 2));
    g_GateTicking = false;
    g_GateWave = 0;
    g_GateLooking = false;
    g_GateLooks = 0;
    g_GateOpenBetween = 0;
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
    if (!g_GateHooked)
    {
        g_GateHooked = true;
        HookEvent("teamplay_round_start", Event_GateRoundStart, EventHookMode_PostNoCopy);
        HookEvent("mvm_begin_wave", Event_GateWaveBegin, EventHookMode_PostNoCopy);
        HookEvent("mvm_wave_complete", Event_GateWaveEnd, EventHookMode_PostNoCopy);
        HookEvent("mvm_wave_failed", Event_GateWaveEnd, EventHookMode_PostNoCopy);
    }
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
    for (int index = 0; name[0] != '\0' && index < g_GateNames.Length; index++)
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

// The map's gate doors now, and how many are open or opening.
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

void StartGateLook(float after)
{
    g_GateLooking = true;
    g_GateLookFrom = GetGameTime() + after;
    if (!g_GateTicking)
    {
        g_GateTicking = true;
        CreateTimer(1.0, Timer_GateLook, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
    }
}

public void Event_GateRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    StartGateLook(GATE_FROM_START);
}

public void Event_GateWaveEnd(Event event, const char[] name, bool dontBroadcast)
{
    StartGateLook(GATE_AFTER_END);
}

public Action Timer_GateLook(Handle timer)
{
    if (g_GateLooking && GetGameTime() >= g_GateLookFrom && IsAttackMode())
    {
        int total;
        int open = CountOpenGates(total);
        g_GateLooks++;
        g_GateOpenBetween = open > g_GateOpenBetween ? open : g_GateOpenBetween;
    }
    return Plugin_Continue;
}

public void Event_GateWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    g_GateLooking = false;
    if (!IsAttackMode() || g_GateNames == null)
    {
        return;
    }
    g_GateWave++;
    int total;
    g_GateOpenAtStart = CountOpenGates(total);
    CreateTimer(GATE_AFTER, Timer_GateAfter, g_GateWave, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_GateAfter(Handle timer, any wave)
{
    int total;
    int open = CountOpenGates(total);
    char map[PLATFORM_MAX_PATH];
    char names[256];
    char gate[GATE_NAME];
    GetCurrentMap(map, sizeof(map));
    for (int index = 0; index < g_GateNames.Length; index++)
    {
        g_GateNames.GetString(index, gate, sizeof(gate));
        Format(names, sizeof(names), "%s%s%s", names, index > 0 ? "," : "", gate);
    }
    PrintToServer("[HOSTCHECK] GATES map=%s wave=%d gates=%d looks=%d open_between=%d open_at_start=%d open_after=%d names=%s",
        map, wave, total, g_GateLooks, g_GateOpenBetween, g_GateOpenAtStart, open, names[0] != '\0' ? names : "-");
    g_GateLooks = 0;
    g_GateOpenBetween = 0;
    return Plugin_Stop;
}
