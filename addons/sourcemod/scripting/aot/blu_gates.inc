// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_GATES_INCLUDED
    #endinput
#endif
#define _AOT_BLU_GATES_INCLUDED

// AOT: attacking as BLU (blu_attack.inc), BLU stays in its spawn until the
// wave starts, as the attackers stay behind their gates in a normal setup.
//   - The map's gates. In Mann vs. Machine every round start ends the map
//     timer's setup at once: its OnSetupFinished fires with the round still
//     between waves, before anybody is ready. The host check saw it on
//     pl_upward, where game_timer's output opened all six BLU exit doors
//     about 15 seconds before the wave. Between waves AOT holds that output
//     back. At the wave's start the map's timer ends its setup for real
//     (attack_timer.inc), and the map opens its gates itself, with its own
//     sounds and relays. A lost wave restarts the round, which shuts the
//     gates again.
//   - A won wave restarts nothing (wave_finish.inc), and the gates stay open.
//     A moment after it AOT closes them (blu_gates_lump.inc says which doors
//     they are); a gate with a player in it waits until it is free. A gate
//     that killed itself as it opened (cp_outpost, #104) was made again,
//     shut, by the put back a moment earlier. When the next wave begins AOT
//     opens what it closed: the map's timer is out of its setup then and
//     would not open them again.
//   - A map can open its gates itself at the round start: cp_gravelpit_snowy
//     has a relay that opens every door while TF2 waits for players, which it
//     does at each round start here. AOT closes those the same way.
//   - An exit without such a gate (a door that opens for any BLU player, or
//     no door at all): a BLU human who spawned between waves and walks out of
//     BLU's respawn room is put back inside, where it last stood, until the
//     wave starts, and sees a barrier there (blu_barrier.inc). A human
//     respawned as a wave is won spawned with the wave still running: when
//     AOT closes the gates it is held too, if it stands in the room. A living
//     human who kept its place after a wave (it is out
//     of the room then) walks where it likes.
// aot_blu_spawn_hold 0 switches both off. Included from aot.sp.

#include "blu_gates_lump.inc"

// A human pushing at the exit gets the hint this often.
#define AOT_BLU_HOLD_HINT 3.0
// After a won wave: the gates close then (a payload map is put back at 2 s,
// payload_reset.inc), and a gate in use is tried again this often.
#define AOT_BLU_GATES_CLOSE_DELAY 3.0
#define AOT_BLU_GATES_CLOSE_AGAIN 1.0
// After a round start: the map has set its gates up; AOT closes the open ones
// and says what they are.
#define AOT_BLU_GATES_LOOK_DELAY 3.0
// After a wave begins: its timer ends the setup a second in (attack_timer.inc)
// and the doors take a moment.
#define AOT_BLU_GATES_OPEN_DELAY 4.0
// A shut gate this near a human out of the room keeps it in by itself.
#define AOT_BLU_GATE_NEAR 768.0
// func_door's m_toggle_state (TS_AT_BOTTOM, TS_GOING_DOWN in the SDK).
#define AOT_BLU_GATE_CLOSED 1
#define AOT_BLU_GATE_CLOSING 3

ConVar g_CvarAotBluSpawnHold;
// The human spawned between waves and is held in BLU's spawn room.
bool g_AotBluHeld[MAXPLAYERS + 1];
// Where it last stood inside the room; false until it stood there.
bool g_AotBluHeldInside[MAXPLAYERS + 1];
float g_AotBluHeldAt[MAXPLAYERS + 1][3];
float g_AotBluHeldHintAt[MAXPLAYERS + 1];
// Put back since it spawned: traced once, not at every touch or tick.
bool g_AotBluHeldTraced[MAXPLAYERS + 1];
// The map's setup outputs held back this round, and the humans put back since
// the last wave began, each counted once.
int g_AotBluGatesHeld;
int g_AotBluHeldBack;
// The gate doors AOT closed between waves (entity references), for the
// next wave's start; a new wave's end or start stops the closing.
ArrayList g_AotBluGatesClosed;
int g_AotBluGatesSerial;
// The gate doors that were shut as the wave began.
int g_AotBluGatesShut;
// The humans in the room are held once per won wave, not at each try again.
bool g_AotBluGatesHoldDone;
bool g_AotBluGatesLookDue;

void InitAotBluGates()
{
    g_CvarAotBluSpawnHold = CreateConVar("aot_blu_spawn_hold", "1", "Attacking as BLU: keep BLU's spawn gates shut and BLU's humans in their spawn room until each wave starts (0: the map's gates open at the round start, as TF2 opens them)", _, true, 0.0, true, 1.0);
    HookEntityOutput("team_round_timer", "OnSetupFinished", OnAotBluGatesSetupFinished);
    HookEvent("teamplay_round_start", OnAotBluGatesRoundStart, EventHookMode_PostNoCopy);
    HookEvent("mvm_begin_wave", OnAotBluGatesWaveBegin, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", OnAotBluGatesWaveWon, EventHookMode_PostNoCopy);
    g_AotBluGatesClosed = new ArrayList();
}

// Between waves, attacking, on a normal map.
bool IsAotBluSpawnHeld()
{
    return g_CvarAotBluSpawnHold.BoolValue && IsAotBluAttack() && IsAotMvmGame() && AreAotMapRulesWanted() && !IsAotWaveRunning();
}

// ---- The map's gates --------------------------------------------------------------

public Action OnAotBluGatesSetupFinished(const char[] output, int caller, int activator, float delay)
{
    // nav.inc opens the gates to make a mesh, with no humans on the server.
    if (g_AotNavGatesOpen || !IsAotBluSpawnHeld())
    {
        return Plugin_Continue;
    }
    g_AotBluGatesHeld++;
    if (g_AotBluGatesHeld == 1)
    {
        char name[64];
        GetEntPropString(caller, Prop_Data, "m_iName", name, sizeof(name));
        LogMessage("AOT: %s's round timer \"%s\" ends its setup at the round start in Mann vs. Machine; AOT holds it back, so BLU's gates open when the wave starts", g_AotMap, name);
        AotTrace("aot_blu_gates", "held=timer name=%s", name);
    }
    return Plugin_Handled;
}

public void OnAotBluGatesRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    g_AotBluGatesHeld = 0;
    g_AotBluHeldBack = 0;
    // The restart made the gates again, shut.
    g_AotBluGatesClosed.Clear();
    if (!g_AotBluGatesLookDue)
    {
        g_AotBluGatesLookDue = true;
        CreateTimer(AOT_BLU_GATES_LOOK_DELAY, Timer_AotBluGatesLook);
    }
}

// Before wave 1 and after a lost wave. The humans are held since they spawned.
public Action Timer_AotBluGatesLook(Handle timer)
{
    g_AotBluGatesLookDue = false;
    if (!g_AotNavGatesOpen && IsAotBluSpawnHeld())
    {
        g_AotBluGatesHoldDone = true;
        int waiting;
        int closed = ShutAotBluGates(waiting);
        SayAotBluGates("round", closed, waiting);
        if (waiting > 0)
        {
            CreateTimer(AOT_BLU_GATES_CLOSE_AGAIN, Timer_AotBluGatesClose, g_AotBluGatesSerial, TIMER_FLAG_NO_MAPCHANGE);
        }
    }
    return Plugin_Stop;
}

public void OnAotBluGatesWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    g_AotBluGatesSerial++;
    // Counted before AOT opens the first one.
    int shut;
    CountAotBluGates(shut);
    int opened = OpenAotBluGatesClosed();
    if (IsAotBluAttack() && AreAotMapRulesWanted())
    {
        LogMessage("AOT: wave %d begins on %s: BLU's spawn opens (setup outputs held back: %d, humans kept inside: %d, gates AOT opens again: %d)", GetAotWave(), g_AotMap, g_AotBluGatesHeld, g_AotBluHeldBack, opened);
        AotTrace("aot_blu_gates", "open=wave held=%d kept=%d reopened=%d", g_AotBluGatesHeld, g_AotBluHeldBack, opened);
    }
    g_AotBluHeldBack = 0;
    for (int client = 1; client <= MaxClients; client++)
    {
        ForgetAotBluHold(client);
    }
    if (IsAotBluAttack() && AreAotMapRulesWanted() && shut > 0)
    {
        g_AotBluGatesShut = shut;
        CreateTimer(AOT_BLU_GATES_OPEN_DELAY, Timer_AotBluGatesOpen, g_AotBluGatesSerial, TIMER_FLAG_NO_MAPCHANGE);
    }
}

// A gate that deletes itself as it opens (cp_outpost) is open too. Gates of a
// later part of the map stay shut.
public Action Timer_AotBluGatesOpen(Handle timer, any serial)
{
    if (serial != g_AotBluGatesSerial || !IsAotWaveRunning())
    {
        return Plugin_Stop;
    }
    int shut;
    CountAotBluGates(shut);
    int opened = g_AotBluGatesShut - shut;
    LogMessage("AOT: wave %d runs on %s: %d of BLU's %d shut gate doors have opened", GetAotWave(), g_AotMap, opened, g_AotBluGatesShut);
    AotTrace("aot_blu_gates_open", "wave=%d opened=%d gates=%d", GetAotWave(), opened, g_AotBluGatesShut);
    return Plugin_Stop;
}

// ---- Closed between waves ---------------------------------------------------------

public void OnAotBluGatesWaveWon(Event event, const char[] name, bool dontBroadcast)
{
    g_AotBluGatesSerial++;
    g_AotBluGatesHoldDone = false;
    if (g_CvarAotBluSpawnHold.BoolValue && IsAotBluAttack() && IsAotMvmGame() && AreAotMapRulesWanted())
    {
        CreateTimer(AOT_BLU_GATES_CLOSE_DELAY, Timer_AotBluGatesClose, g_AotBluGatesSerial, TIMER_FLAG_NO_MAPCHANGE);
    }
}

public Action Timer_AotBluGatesClose(Handle timer, any serial)
{
    if (serial != g_AotBluGatesSerial || g_AotNavGatesOpen || !IsAotBluSpawnHeld())
    {
        return Plugin_Stop;
    }
    bool first = !g_AotBluGatesHoldDone;
    if (first)
    {
        g_AotBluGatesHoldDone = true;
        // HoldAotBluSpawnExit lets go at once of whoever stands out of the room.
        for (int client = 1; client <= MaxClients; client++)
        {
            if (!g_AotBluHeld[client] && IsAotBluHuman(client) && IsPlayerAlive(client))
            {
                ForgetAotBluHold(client);
                g_AotBluHeld[client] = true;
            }
        }
    }
    int waiting;
    int closed = ShutAotBluGates(waiting);
    if (first || closed > 0)
    {
        SayAotBluGates("won", closed, waiting);
    }
    if (waiting > 0)
    {
        CreateTimer(AOT_BLU_GATES_CLOSE_AGAIN, Timer_AotBluGatesClose, serial, TIMER_FLAG_NO_MAPCHANGE);
    }
    return Plugin_Stop;
}

// Closes the open gates; how many it closed, and how many wait for a player.
int ShutAotBluGates(int &waiting)
{
    waiting = 0;
    int closed;
    int door = -1;
    while ((door = FindEntityByClassname(door, "func_door*")) != -1)
    {
        if (!IsAotBluGate(door) || IsAotBluGateShut(door))
        {
            continue;
        }
        // A door closing on a player blocks or hurts it.
        if (IsAotPlayerNear(door))
        {
            waiting++;
            continue;
        }
        AcceptEntityInput(door, "Close");
        int ref = EntIndexToEntRef(door);
        if (g_AotBluGatesClosed.FindValue(ref) == -1)
        {
            g_AotBluGatesClosed.Push(ref);
        }
        closed++;
    }
    return closed;
}

bool IsAotBluGateShut(int door)
{
    int state = GetEntProp(door, Prop_Data, "m_toggle_state");
    return state == AOT_BLU_GATE_CLOSED || state == AOT_BLU_GATE_CLOSING;
}

// How many gate doors there are now, and how many of them are shut.
int CountAotBluGates(int &shut)
{
    int gates;
    int door = -1;
    shut = 0;
    while ((door = FindEntityByClassname(door, "func_door*")) != -1)
    {
        if (IsAotBluGate(door))
        {
            gates++;
            shut += IsAotBluGateShut(door) ? 1 : 0;
        }
    }
    return gates;
}

// TF2 already counts the next wave here.
void SayAotBluGates(const char[] when, int closed, int waiting)
{
    int shut;
    int gates = CountAotBluGates(shut);
    if (gates == 0)
    {
        LogMessage("AOT: %s has no gates on BLU's spawn that its setup opens; AOT keeps BLU inside until wave %d begins", g_AotMap, GetAotWave());
    }
    else
    {
        LogMessage("AOT: BLU's gates on %s before wave %d: %d of %d gate doors are shut (%d closed by AOT now, %d wait for a player in the way)", g_AotMap, GetAotWave(), shut, gates, closed, waiting);
    }
    AotTrace("aot_blu_gates", "when=%s wave=%d shut=%d gates=%d closed=%d waiting=%d", when, GetAotWave(), shut, gates, closed, waiting);
}

// A gate that keeps BLU in stands shut near this place.
bool IsAotShutGateNear(const float at[3])
{
    float middle[3];
    int door = -1;
    while ((door = FindEntityByClassname(door, "func_door*")) != -1)
    {
        if (IsAotBluGate(door) && IsAotBluGateShut(door))
        {
            GetAotEntityCenter(door, middle);
            if (GetVectorDistance(at, middle) < AOT_BLU_GATE_NEAR)
            {
                return true;
            }
        }
    }
    return false;
}

// The gates AOT closed, opened again; how many it opened.
int OpenAotBluGatesClosed()
{
    int opened;
    for (int index = 0; index < g_AotBluGatesClosed.Length; index++)
    {
        int door = EntRefToEntIndex(g_AotBluGatesClosed.Get(index));
        if (door == INVALID_ENT_REFERENCE)
        {
            continue;
        }
        if (!IsAotBluGateShut(door))
        {
            continue;
        }
        // TF2 does not open a locked door; the map's lock stays on.
        bool locked = GetEntProp(door, Prop_Data, "m_bLocked") != 0;
        if (locked)
        {
            AcceptEntityInput(door, "Unlock");
        }
        AcceptEntityInput(door, "Open");
        if (locked)
        {
            AcceptEntityInput(door, "Lock");
        }
        opened++;
    }
    g_AotBluGatesClosed.Clear();
    return opened;
}

// ---- The room's exit --------------------------------------------------------------

// A BLU human spawns: between waves it stays in the room.
void OnAotBluGatesPlayerSpawn(int client)
{
    ForgetAotBluHold(client);
    g_AotBluHeld[client] = IsAotBluHuman(client) && IsAotBluSpawnHeld();
}

// From blu_spawn.inc, on every touch of a respawn room and on the tick.
void HoldAotBluSpawnExit(int client, bool inside)
{
    if (!g_AotBluHeld[client])
    {
        return;
    }
    if (!IsAotBluHuman(client) || !IsPlayerAlive(client) || !IsAotBluSpawnHeld())
    {
        ForgetAotBluHold(client);
        return;
    }
    if (inside)
    {
        GetClientAbsOrigin(client, g_AotBluHeldAt[client]);
        g_AotBluHeldInside[client] = true;
        return;
    }
    if (!g_AotBluHeldInside[client])
    {
        // It spawned outside the room: nothing to hold it in.
        ForgetAotBluHold(client);
        return;
    }
    float still[3];
    float outside[3];
    GetClientAbsOrigin(client, outside);
    if (IsAotShutGateNear(outside))
    {
        return;
    }
    AddAotBluBarrier(g_AotBluHeldAt[client], outside);
    TeleportEntity(client, g_AotBluHeldAt[client], NULL_VECTOR, still);
    if (!g_AotBluHeldTraced[client])
    {
        g_AotBluHeldBack++;
        g_AotBluHeldTraced[client] = true;
        AotTrace("aot_blu_gates", "kept=%N x=%.0f y=%.0f z=%.0f", client, g_AotBluHeldAt[client][0], g_AotBluHeldAt[client][1], g_AotBluHeldAt[client][2]);
    }
    if (AotDue(g_AotBluHeldHintAt[client], AOT_BLU_HOLD_HINT))
    {
        char hint[AOT_HINT_TEXT];
        AotText(client, hint, sizeof(hint), "BLU's spawn opens when the wave starts.");
        PrintHintText(client, "%s", hint);
    }
}

void ForgetAotBluHold(int client)
{
    g_AotBluHeld[client] = false;
    g_AotBluHeldInside[client] = false;
    g_AotBluHeldTraced[client] = false;
}
