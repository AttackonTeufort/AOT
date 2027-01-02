// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ROBOT_SIZE_INCLUDED
    #endinput
#endif
#define _AOT_ROBOT_SIZE_INCLUDED

// AOT: proof that a normal robot never has a giant's size
// (github.com/AttackonTeufort/AOT/issues/29). Included from aot.sp, after
// fit.inc and giant_grow.inc.
//
// TF2 keeps a robot's player from one life to the next, and AOT remembers a
// shrunk giant's full size on it (fit.inc). Before 1.2.0 a normal robot on a
// player that had been a giant grew to that giant's size. TF2 sets each
// robot's size at its spawn, from its mission; this checks every normal
// robot (not a giant, not a Sentry Buster) of an AOT map against it:
// - AOT_SIZE_SPAWN_DELAY after its spawn, once its mission has set its size,
//   it must carry nothing AOT remembered of an earlier life;
// - at every look of the fit tick after that, it must not be bigger than its
//   mission made it.
// A miss is logged and put right at once, at most once a life:
//   AOT: normal robot <name> (<class>) on <map> at scale <s> <at its spawn|out
//        on the map> (giant=0, remembered=<size AOT kept|none>, mission=<its
//        size>); size reset to <its size>
// and at each wave's end one line counts that wave's robots:
//   AOT: wave <n> on <map>: <x> normal robots spawned, <y> at a giant's size (<g> giants)

// After the spawner has set the robot's size and giant status, and after
// giant_grow.inc has made a giant small (0.1 s).
#define AOT_SIZE_SPAWN_DELAY 0.25
// cp_carrier's script makes a robot three times the size before it hands it the
// flag. A normal robot is not meant to be this big.
#define AOT_SIZE_FROM_MAP 2.9

// The size its mission gave a normal robot in this life; 0.0 for a giant, or
// before the spawn check and its first flag.
float g_AotSizeOwn[MAXPLAYERS + 1];
// Any robot's size just before its first flag in this life, or 0.0.
float g_AotSizeBeforeFlag[MAXPLAYERS + 1];
bool g_AotSizeBadLife[MAXPLAYERS + 1];
int g_AotSizeWave;
int g_AotSizeNormal;
int g_AotSizeGiants;
int g_AotSizeBad;

// From player_spawn (modes.inc), after ForgetAotFitLife.
void OnAotRobotSizeSpawn(int client)
{
    g_AotSizeOwn[client] = 0.0;
    g_AotSizeBeforeFlag[client] = 0.0;
    g_AotSizeBadLife[client] = false;
    if (!g_AotRuntime)
    {
        return;
    }
    DataPack pack;
    CreateDataTimer(AOT_SIZE_SPAWN_DELAY, Timer_AotRobotSize, pack, TIMER_FLAG_NO_MAPCHANGE);
    pack.WriteCell(GetClientUserId(client));
    pack.WriteCell(g_AotFitLife[client]);
}

// From each flag a robot takes (bomb_carrier.inc). TF2 hands a flag that is at
// home to a robot that has just spawned, without a touch (Valve's
// tf_bot_fetch_flag.cpp), so ctf_crasher's flag makes it three times the size
// before the spawn check. TF2 sends the event before the flag's outputs, so the
// robot still has its own size here, and the next fit tick gives it that back
// before it can take the map's size for its own.
void NoteAotSizeBeforeFlag(int client)
{
    if (!g_AotRuntime || !IsAotRobot(client) || g_AotSizeBeforeFlag[client] > 0.0)
    {
        return;
    }
    float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    bool giant = IsAotGiant(client);
    if (!giant && scale >= AOT_SIZE_FROM_MAP)
    {
        scale = 1.0;
    }
    g_AotSizeBeforeFlag[client] = scale;
    if (g_AotSizeOwn[client] <= 0.0 && !giant && !IsAotSentryBuster(client))
    {
        g_AotSizeOwn[client] = GetAotOwnSize(client, scale);
        AotTrace("robot_size_flag", "map=%s client=%d scale=%.2f giant=0", g_AotMap, client, scale);
    }
    else if (giant)
    {
        AotTrace("robot_size_flag", "map=%s client=%d scale=%.2f giant=1", g_AotMap, client, scale);
    }
}

// The size its mission gave a normal robot that has this scale now. The fit
// tick may have shrunk it in its spawn room already in this life.
float GetAotOwnSize(int client, float scale)
{
    return g_AotFitUser[client] == GetClientUserId(client) && g_AotFitScale[client] > scale ? g_AotFitScale[client] : scale;
}

// For giant_grow.inc, just after the spawn: a giant's full size, not the one the
// map gave it with its flag.
float GetAotGiantFullSize(int client, float scale)
{
    float before = g_AotSizeBeforeFlag[client];
    return before > 0.0 && before < scale ? before : scale;
}

public Action Timer_AotRobotSize(Handle timer, DataPack pack)
{
    pack.Reset();
    int userid = pack.ReadCell();
    int client = GetClientOfUserId(userid);
    if (client == 0 || g_AotFitLife[client] != pack.ReadCell() || !g_AotRuntime || !IsAotRobot(client))
    {
        return Plugin_Stop;
    }
    int wave = GetAotWave();
    if (wave > 0)
    {
        g_AotSizeWave = wave;
    }
    if (IsAotGiant(client) || IsAotSentryBuster(client))
    {
        g_AotSizeGiants++;
        return Plugin_Stop;
    }
    g_AotSizeNormal++;
    float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    // The fit tick has started this life already, or nothing may be remembered yet.
    bool thisLife = g_AotFitUser[client] == userid;
    // Known already when it took a flag first (NoteAotSizeBeforeFlag).
    if (g_AotSizeOwn[client] <= 0.0)
    {
        g_AotSizeOwn[client] = GetAotOwnSize(client, scale);
    }
    if (!thisLife && (g_AotFitScale[client] > 0.0 || g_AotFitGrow[client]))
    {
        ReportAotRobotSize(client, scale, "at its spawn");
    }
    return Plugin_Stop;
}

// From the fit tick (fit.inc), for each robot of an AOT map.
void CheckAotRobotSize(int client)
{
    // A robot made a giant during its life (a VSH boss) has a giant's size by right.
    if (g_AotSizeOwn[client] <= 0.0 || g_AotSizeBadLife[client] || IsAotGiant(client))
    {
        return;
    }
    float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    if (scale > g_AotSizeOwn[client] + 0.01)
    {
        ReportAotRobotSize(client, scale, "out on the map");
    }
}

// ctf_crasher and cp_carrier make whoever takes their flag three times the
// size (the flag's OnPickup1, the map's script). It is no intel (type 0), and
// the size is the map's, not one AOT carried over. The robot still gets its own
// size back: at 3.00 it sticks in the map.
bool IsAotSizedByMap(int client)
{
    int flag = GetEntPropEnt(client, Prop_Send, "m_hItem");
    return g_AotFitScale[client] <= 0.0 && flag > MaxClients && HasEntProp(flag, Prop_Send, "m_nType") && GetEntProp(flag, Prop_Send, "m_nType") != 0;
}

// A normal robot with a giant's size, or with one remembered: logged, and its
// own size back with nothing remembered.
void ReportAotRobotSize(int client, float scale, const char[] when)
{
    float remembered = g_AotFitScale[client];
    float own = g_AotSizeOwn[client];
    bool byMap = IsAotSizedByMap(client);
    char remember[16];
    if (remembered > 0.0)
    {
        FormatEx(remember, sizeof(remember), "%.2f", remembered);
    }
    else
    {
        strcopy(remember, sizeof(remember), "none");
    }
    // bomb_deploy_copy.inc's names, in TF2's class order.
    int index = view_as<int>(TF2_GetPlayerClass(client));
    char class[16] = "unknown";
    if (index > 0 && index < sizeof(g_AotRobotClassNames))
    {
        strcopy(class, sizeof(class), g_AotRobotClassNames[index]);
    }
    g_AotSizeBadLife[client] = true;
    g_AotSizeBad += byMap ? 0 : 1;
    ResetAotFit(client, GetClientUserId(client));
    SetAotRobotScale(client, own);
    LogMessage("AOT: normal robot %N (%s) on %s at scale %.2f %s (giant=0, remembered=%s, mission=%.2f); size reset to %.2f",
        client, class, g_AotMap, scale, when, remember, own, own);
    AotTrace(byMap ? "robot_size_map" : "robot_size_bad", "map=%s client=%d scale=%.2f remembered=%.2f mission=%.2f", g_AotMap, client, scale, remembered, own);
}

// At each wave's end (modes.inc): that wave's count, then a fresh one.
void OnAotRobotSizeWaveEnd()
{
    if (g_AotRuntime && g_AotSizeNormal + g_AotSizeGiants > 0)
    {
        LogMessage("AOT: wave %d on %s: %d normal robots spawned, %d at a giant's size (%d giants)", g_AotSizeWave, g_AotMap,
            g_AotSizeNormal, g_AotSizeBad, g_AotSizeGiants);
        AotTrace("robot_size_wave", "map=%s wave=%d normal=%d bad=%d giants=%d", g_AotMap, g_AotSizeWave, g_AotSizeNormal, g_AotSizeBad, g_AotSizeGiants);
    }
    ResetAotRobotSizes();
}

// A new count; at the map's end (modes.inc) too, so a wave cut off by a map
// change does not add to the next map's first wave.
void ResetAotRobotSizes()
{
    g_AotSizeNormal = 0;
    g_AotSizeGiants = 0;
    g_AotSizeBad = 0;
}
