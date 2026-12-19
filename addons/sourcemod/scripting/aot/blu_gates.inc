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
//     sounds and relays. A lost wave, or one BLU won on the objective,
//     restarts the round, which shuts the gates again.
//   - A wave won by destroying every robot restarts nothing, and the gates
//     stay open. A moment after it AOT closes them (blu_gates_lump.inc says
//     which doors they are); a gate with a player in it waits until it is
//     free. When the next wave begins AOT opens what it closed: the map's
//     timer is out of its setup then and would not open them again.
//   - A map without such gates (a door that opens for any BLU player, or no
//     door at all): a BLU human who spawned between waves and walks out of
//     BLU's respawn room is put back inside, where it last stood, until the
//     wave starts. A human respawned as a wave is won spawned with the wave
//     still running: when AOT closes the gates it is held too, if it stands
//     in the room. A living human who kept its place after a wave (it is out
//     of the room then) walks where it likes.
// aot_blu_spawn_hold 0 switches both off. Included from aot.sp.

#include "blu_gates_lump.inc"

// A human pushing at the exit gets the hint this often.
#define AOT_BLU_HOLD_HINT 3.0
// After a won wave: the gates close then (a payload map is put back at 2 s,
// payload_reset.inc), and a gate in use is tried again this often.
#define AOT_BLU_GATES_CLOSE_DELAY 3.0
#define AOT_BLU_GATES_CLOSE_AGAIN 1.0
// func_door's m_toggle_state (TS_AT_TOP, TS_AT_BOTTOM, TS_GOING_UP,
// TS_GOING_DOWN in the SDK): open, closed, opening, closing.
#define AOT_BLU_GATE_OPEN 0
#define AOT_BLU_GATE_CLOSED 1
#define AOT_BLU_GATE_OPENING 2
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
// The map's setup outputs held back this round, and humans put back.
int g_AotBluGatesHeld;
int g_AotBluHeldBack;
// The gate doors AOT closed after a won wave (entity references), for the
// next wave's start; a new wave's end or start stops the closing.
ArrayList g_AotBluGatesClosed;
int g_AotBluGatesSerial;
// The humans in the room are held once per won wave, not at each try again.
bool g_AotBluGatesHoldDone;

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
}

public void OnAotBluGatesWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    g_AotBluGatesSerial++;
    int opened = OpenAotBluGatesClosed();
    if (IsAotBluAttack() && (g_AotBluGatesHeld > 0 || g_AotBluHeldBack > 0 || opened > 0))
    {
        LogMessage("AOT: wave %d begins on %s: BLU's spawn opens (setup outputs held back: %d, humans kept inside: %d, gates AOT opens again: %d)", GetAotWave(), g_AotMap, g_AotBluGatesHeld, g_AotBluHeldBack, opened);
        AotTrace("aot_blu_gates", "open=wave held=%d kept=%d reopened=%d", g_AotBluGatesHeld, g_AotBluHeldBack, opened);
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        ForgetAotBluHold(client);
    }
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
    if (!g_AotBluGatesHoldDone)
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
    static const char classes[][] = { "func_door", "func_door_rotating" };
    int gates;
    int closed;
    int waiting;
    for (int kind = 0; kind < sizeof(classes); kind++)
    {
        int door = -1;
        while ((door = FindEntityByClassname(door, classes[kind])) != -1)
        {
            if (!IsAotBluGate(door))
            {
                continue;
            }
            gates++;
            int state = GetEntProp(door, Prop_Data, "m_toggle_state");
            if (state != AOT_BLU_GATE_OPEN && state != AOT_BLU_GATE_OPENING)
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
    }
    if (closed > 0)
    {
        // TF2 already counts the next wave here.
        LogMessage("AOT: BLU's gates on %s close until wave %d begins (%d of %d gate doors closed now, %d wait for a player in the way)", g_AotMap, GetAotWave(), closed, gates, waiting);
        AotTrace("aot_blu_gates", "closed=%d gates=%d waiting=%d", closed, gates, waiting);
    }
    if (waiting > 0)
    {
        CreateTimer(AOT_BLU_GATES_CLOSE_AGAIN, Timer_AotBluGatesClose, serial, TIMER_FLAG_NO_MAPCHANGE);
    }
    return Plugin_Stop;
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
        int state = GetEntProp(door, Prop_Data, "m_toggle_state");
        if (state != AOT_BLU_GATE_CLOSED && state != AOT_BLU_GATE_CLOSING)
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
    TeleportEntity(client, g_AotBluHeldAt[client], NULL_VECTOR, still);
    g_AotBluHeldBack++;
    if (!g_AotBluHeldTraced[client])
    {
        g_AotBluHeldTraced[client] = true;
        AotTrace("aot_blu_gates", "kept=%N x=%.0f y=%.0f z=%.0f", client, g_AotBluHeldAt[client][0], g_AotBluHeldAt[client][1], g_AotBluHeldAt[client][2]);
    }
    if (AotDue(g_AotBluHeldHintAt[client], AOT_BLU_HOLD_HINT))
    {
        PrintHintText(client, "BLU's spawn opens when the wave starts");
    }
}

void ForgetAotBluHold(int client)
{
    g_AotBluHeld[client] = false;
    g_AotBluHeldInside[client] = false;
    g_AotBluHeldTraced[client] = false;
}
