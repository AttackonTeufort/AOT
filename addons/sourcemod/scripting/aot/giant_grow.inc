// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GIANT_GROW_INCLUDED
    #endinput
#endif
#define _AOT_GIANT_GROW_INCLUDED

// AOT: giants leave their spawn room at normal size and grow outside it.
// Included from aot.sp, after fit.inc.
//
// A normal map's spawn room doors are made for normal players; a giant
// wedged in them (fit.inc). With aot_giant_grow on, a giant robot that spawns
// in its spawn room is made normal size at once and walks out like any robot.
// The first moment it is out with room for its full size, it grows back to
// the size its mission gave it over half a second, with the giant's entrance
// sound. Its health, attributes and giant status never change: only its size
// does, and it never shrinks back (fit.inc may still shrink it at a doorway
// out on the map, as before). Sentry Busters stay normal size (fit.inc). A
// giant that spawns outside a spawn room keeps its size.

#define AOT_GROW_TIME 0.5
#define AOT_GROW_SOUND "MVM.GiantHeavyEntrance"
// After the spawner has set the robot's size and giant status.
#define AOT_GROW_SPAWN_DELAY 0.1
// Seconds a giant may be out at normal size before a trace says it waits: one
// steps out of a door, and has no room for its full size, a moment before.
#define AOT_GROW_WAIT 10.0

// Said for this trip out.
bool g_AotGrowWaitSaid[MAXPLAYERS + 1];

ConVar g_CvarAotGiantGrow;

void InitAotGiantGrow()
{
    g_CvarAotGiantGrow = CreateConVar("aot_giant_grow", "1", "Giant robots leave their spawn room at normal size and grow to full size outside it (0: giants spawn at full size)", _, true, 0.0, true, 1.0);
}

// From player_spawn (modes.inc).
void OnAotGiantGrowSpawn(int client)
{
    if (client > 0 && g_AotRuntime && g_CvarAotGiantGrow.BoolValue)
    {
        CreateTimer(AOT_GROW_SPAWN_DELAY, Timer_AotGiantSmall, GetClientUserId(client), TIMER_FLAG_NO_MAPCHANGE);
    }
}

public Action Timer_AotGiantSmall(Handle timer, int userid)
{
    int client = GetClientOfUserId(userid);
    if (client == 0 || !g_AotRuntime || !IsAotRobot(client) || !IsAotGiant(client) || IsAotSentryBuster(client))
    {
        return Plugin_Stop;
    }
    float full = GetAotGiantFullSize(client, GetEntPropFloat(client, Prop_Send, "m_flModelScale"));
    float origin[3];
    GetClientAbsOrigin(client, origin);
    if (full <= 1.01 || !(TF2_IsPlayerInCondition(client, TFCond_UberchargedHidden) || IsAotInTeamSpawnRoom(origin, GetClientTeam(client))))
    {
        return Plugin_Stop;
    }
    // This life's fit starts here, so the tick (fit.inc) knows its full size.
    ResetAotFit(client, userid);
    g_AotFitScale[client] = full;
    g_AotFitStep[client] = sizeof(g_AotFitSteps);
    g_AotFitGrow[client] = true;
    SetAotRobotScale(client, 1.0);
    AotTrace("giant_small", "map=%s client=%d full=%.2f", g_AotMap, client, full);
    return Plugin_Stop;
}

// From the tick (fit.inc), each time a giant waiting to grow is out of its
// spawn room. False while it has no room for its full size there.
bool GrowAotGiant(int client, const float origin[3])
{
    float from = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    if (!RegrowAotRobot(client, origin, AOT_GROW_TIME))
    {
        // Once per trip out: the check tells a giant kept small outside from
        // one whose wave ended before it left.
        if (g_AotFitOutsideAt[client] <= 0.0)
        {
            g_AotFitOutsideAt[client] = GetGameTime();
            g_AotGrowWaitSaid[client] = false;
            AotTrace("giant_outside", "map=%s client=%d", g_AotMap, client);
        }
        else if (!g_AotGrowWaitSaid[client] && GetGameTime() - g_AotFitOutsideAt[client] >= AOT_GROW_WAIT)
        {
            g_AotGrowWaitSaid[client] = true;
            AotTrace("giant_waits", "map=%s client=%d x=%.0f y=%.0f z=%.0f", g_AotMap, client, origin[0], origin[1], origin[2]);
        }
        return false;
    }
    g_AotFitGrow[client] = false;
    EmitGameSoundToAll(AOT_GROW_SOUND, client);
    DataPack pack;
    CreateDataTimer(AOT_GROW_TIME + 0.3, Timer_AotGiantGrown, pack, TIMER_FLAG_NO_MAPCHANGE);
    pack.WriteCell(GetClientUserId(client));
    pack.WriteFloat(g_AotFitScale[client]);
    pack.WriteCell(g_AotFitLife[client]);
    LogMessage("AOT: %N left its spawn room on %s; grows from %.2f to its full %.2f", client, g_AotMap, from + 0.005, g_AotFitScale[client] + 0.005);
    AotTrace("giant_grow", "client=%d from=%.2f to=%.2f", client, from, g_AotFitScale[client]);
    return true;
}

// Once the growth is over: the size is set outright if the game did not get
// there (an input it ignored), so a giant never stays small. Only in the same
// life: TF2 keeps the userid when the giant dies, and a normal robot spawned
// on its player within the timer was set to the giant's size (issue #29).
public Action Timer_AotGiantGrown(Handle timer, DataPack pack)
{
    pack.Reset();
    int client = GetClientOfUserId(pack.ReadCell());
    float full = pack.ReadFloat();
    int life = pack.ReadCell();
    if (client == 0 || g_AotFitLife[client] != life || !IsAotRobot(client) || !IsAotGiant(client) || !g_AotFitRegrown[client])
    {
        return Plugin_Stop;
    }
    float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    if (FloatAbs(scale - full) > 0.01)
    {
        SetAotRobotScale(client, full);
    }
    AotTrace("giant_grown", "map=%s client=%d scale=%.2f was=%.2f", g_AotMap, client, full, scale);
    return Plugin_Stop;
}
