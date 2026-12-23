// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_FREE_INCLUDED
    #endinput
#endif
#define _AOT_BLU_FREE_INCLUDED

// AOT: a BLU human can move from the first second of a wave and of each life.
// A player on cp_outpost stood on its spawn point for two lives and could not
// move, not even flying (noclip), until it joined again (#106). What held it
// was not in the server's log. So AOT looks, frees and says what it saw:
//   - a second after a wave begins, and after each spawn in a wave: a human
//     TF2 holds (frozen, at controls, no way of moving) or wedged in the map
//     is freed at once. The wave's line says how many can move;
//   - all through a wave: a human who pushes its movement keys for
//     AOT_FREE_AFTER seconds and gets nowhere, with nothing in its way, is
//     freed; still held as long again, it respawns. Walking into a wall, a
//     robot or a building is none of that;
//   - a human that sends no movement keys at all while TF2 counts it at an
//     upgrade station it is nowhere near (the upgrade panel holds the keys)
//     leaves the station after AOT_FREE_IDLE seconds;
//   - a human that kills itself where it spawned: what held it is logged and
//     cleared, so its next life starts clean.
// Freeing a wedged human puts it on the nearest free spot in sight, else it
// respawns. The put back (putback.inc) uses the same for a door made again on
// top of somebody.
// Included from aot.sp, after blu_upgrades.inc.

#define AOT_FREE_LOOK_DELAY 1.0
#define AOT_FREE_EVERY 1.0
#define AOT_FREE_AFTER 4
// Held by TF2's flags alone, with no keys to see: longer than an admin's
// freeze (sm_freeze, 10 seconds).
#define AOT_FREE_FLAGS_AFTER 12
#define AOT_FREE_IDLE 45
// Slower than this many units a second is not moving; a Heavy crouching with
// its gun spinning does about 36.
#define AOT_FREE_MOVED 24.0
// Freed again at most this often.
#define AOT_FREE_AGAIN 30.0
// A life that never got this far from its spawn.
#define AOT_FREE_LEFT 64.0
#define AOT_FREE_STEP 18.0
// A BLU spawn further than this from the human belongs to another room.
#define AOT_FREE_ROOM 2500.0

enum struct AotFreeState
{
    // This second's input: commands, those that walk, and where it began.
    int commands;
    int walking;
    float from[3];
    // The way its input last walked, flat, unit length.
    float heading[3];
    // Seconds in a row: pushing and not moving, held by a flag, no keys.
    int pushing;
    int flagged;
    int idle;
    // This life.
    float spawn[3];
    float spawnAt;
    bool left;
    int lifeCommands;
    int lifeWalking;
    float freedAt;
}

AotFreeState g_AotFree[MAXPLAYERS + 1];
float g_NextAotFreeAt;

void InitAotBluFree()
{
    HookEvent("mvm_begin_wave", OnAotFreeWaveBegin, EventHookMode_PostNoCopy);
    AddCommandListener(OnAotFreeKill, "kill");
    AddCommandListener(OnAotFreeKill, "explode");
}

void ForgetAotBluFree(int client)
{
    AotFreeState none;
    g_AotFree[client] = none;
}

// ---- What the human does -------------------------------------------------------------

// Every command of every player (OnPlayerRunCmdPost, stuck_field.inc).
void NoteAotHumanKeys(int client, int buttons, const float vel[3], const float angles[3])
{
    g_AotFree[client].commands++;
    g_AotFree[client].lifeCommands++;
    if (FloatAbs(vel[0]) + FloatAbs(vel[1]) < 1.0)
    {
        return;
    }
    g_AotFree[client].lifeWalking++;
    // Crouching or using a weapon can stop a player by itself.
    if ((buttons & (IN_DUCK | IN_ATTACK | IN_ATTACK2)) != 0)
    {
        return;
    }
    g_AotFree[client].walking++;
    float flat[3];
    float front[3];
    float right[3];
    float heading[3];
    flat[1] = angles[1];
    GetAngleVectors(flat, front, right, NULL_VECTOR);
    for (int axis = 0; axis < 2; axis++)
    {
        heading[axis] = front[axis] * vel[0] + right[axis] * vel[1];
    }
    NormalizeVector(heading, heading);
    g_AotFree[client].heading = heading;
}

void OnAotBluFreePlayerSpawn(int client)
{
    float freedAt = g_AotFree[client].freedAt;
    ForgetAotBluFree(client);
    g_AotFree[client].freedAt = freedAt;
    g_AotFree[client].spawnAt = GetGameTime();
    float at[3];
    GetClientAbsOrigin(client, at);
    g_AotFree[client].spawn = at;
    g_AotFree[client].from = at;
    if (IsAotBluHuman(client) && IsAotMvmGame() && IsAotWaveRunning())
    {
        CreateTimer(AOT_FREE_LOOK_DELAY, Timer_AotFreeSpawn, GetClientUserId(client), TIMER_FLAG_NO_MAPCHANGE);
    }
}

public Action Timer_AotFreeSpawn(Handle timer, any userid)
{
    int client = GetClientOfUserId(userid);
    if (IsAotBluHuman(client) && IsPlayerAlive(client) && IsAotWaveRunning())
    {
        FreeAotHeldHuman(client, "after its respawn");
    }
    return Plugin_Stop;
}

public void OnAotFreeWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    if (IsAotMvmGame())
    {
        CreateTimer(AOT_FREE_LOOK_DELAY, Timer_AotFreeWave, _, TIMER_FLAG_NO_MAPCHANGE);
    }
}

public Action Timer_AotFreeWave(Handle timer)
{
    if (!IsAotWaveRunning())
    {
        return Plugin_Stop;
    }
    int living;
    int free;
    int freed;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotBluHuman(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        living++;
        freed += FreeAotHeldHuman(client, "at the wave's start") ? 1 : 0;
        free += IsPlayerAlive(client) && !IsAotHeldByGame(client) && !IsAotWedged(client) ? 1 : 0;
    }
    if (living > 0)
    {
        int shut;
        int gates = CountAotBluGates(shut);
        LogMessage("AOT: wave %d began on %s: BLU released, %d of %d living players can move (%d had to be freed, %d of %d gate doors still shut)", GetAotWave(), g_AotMap, free, living, freed, shut, gates);
        AotTrace("aot_blu_free", "wave=%d free=%d living=%d freed=%d shut=%d gates=%d", GetAotWave(), free, living, freed, shut, gates);
    }
    return Plugin_Stop;
}

void TickAotBluFree()
{
    if (!AotDue(g_NextAotFreeAt, AOT_FREE_EVERY))
    {
        return;
    }
    bool wave = IsAotWaveRunning();
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotBluHuman(client) && IsPlayerAlive(client))
        {
            LookAtAotHuman(client, wave);
        }
        g_AotFree[client].commands = 0;
        g_AotFree[client].walking = 0;
    }
}

// The last second of a living BLU human.
void LookAtAotHuman(int client, bool wave)
{
    float at[3];
    float from[3];
    float spawn[3];
    GetClientAbsOrigin(client, at);
    from = g_AotFree[client].from;
    spawn = g_AotFree[client].spawn;
    g_AotFree[client].from = at;
    if (GetVectorDistance(at, spawn) > AOT_FREE_LEFT)
    {
        g_AotFree[client].left = true;
    }
    int commands = g_AotFree[client].commands;
    if (!wave || IsAotHeldOnPurpose(client))
    {
        g_AotFree[client].pushing = 0;
        g_AotFree[client].flagged = 0;
        g_AotFree[client].idle = 0;
        return;
    }
    if (commands == 0)
    {
        // Its connection hangs: nothing to tell.
        return;
    }
    bool pushed = g_AotFree[client].walking * 5 >= commands * 4 && GetVectorDistance(at, from) < AOT_FREE_MOVED;
    g_AotFree[client].pushing = pushed ? g_AotFree[client].pushing + 1 : 0;
    g_AotFree[client].flagged = IsAotHeldByGame(client) ? g_AotFree[client].flagged + 1 : 0;
    g_AotFree[client].idle = g_AotFree[client].walking == 0 ? g_AotFree[client].idle + 1 : 0;

    if (g_AotFree[client].idle >= AOT_FREE_IDLE && IsAotZoneStale(client))
    {
        SayAotHold(client, "sends no movement keys, at an upgrade station it is not near");
        SetEntProp(client, Prop_Send, "m_bInUpgradeZone", false);
        g_AotFree[client].idle = 0;
    }
    if (g_AotFree[client].flagged >= AOT_FREE_FLAGS_AFTER)
    {
        FreeAotHeldHuman(client, "during the wave");
        g_AotFree[client].flagged = 0;
    }
    if (g_AotFree[client].pushing == AOT_FREE_AFTER)
    {
        if (!FreeAotHeldHuman(client, "while it tried to walk") && !IsAotWayFree(client))
        {
            // It walks into something.
            g_AotFree[client].pushing = 0;
        }
    }
    else if (g_AotFree[client].pushing >= AOT_FREE_AFTER * 2)
    {
        g_AotFree[client].pushing = 0;
        float now = GetGameTime();
        float freedAt = g_AotFree[client].freedAt;
        if (IsAotWayFree(client) && (freedAt == 0.0 || freedAt > now || now - freedAt > AOT_FREE_AGAIN))
        {
            SayAotHold(client, "pushes its movement keys, has a free way and does not move; it respawns");
            g_AotFree[client].freedAt = now;
            LetAotHumanGo(client);
            TF2_RespawnPlayer(client);
        }
    }
}

public Action OnAotFreeKill(int client, const char[] command, int argc)
{
    if (IsAotBluHuman(client) && IsPlayerAlive(client) && IsAotMvmGame() && IsAotWaveRunning() && !g_AotFree[client].left
        && GetGameTime() - g_AotFree[client].spawnAt > 5.0)
    {
        SayAotHold(client, "kills itself where it spawned");
        LetAotHumanGo(client);
        if (IsAotZoneStale(client))
        {
            SetEntProp(client, Prop_Send, "m_bInUpgradeZone", false);
        }
    }
    return Plugin_Continue;
}
