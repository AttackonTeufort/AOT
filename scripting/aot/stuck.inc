// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_STUCK_INCLUDED
    #endinput
#endif
#define _AOT_STUCK_INCLUDED

// AOT: robots that cannot leave their spawn room, the last resort.
// Included from aot.sp.
//
// A robot in its spawn room cannot be hurt, and a wave ends only when every
// robot is gone. The causes found on AOT maps are fixed where they are: a
// goal the robots could not reach (objective.inc, robot_goal.inc) and giants
// too big for a door (fit.inc). A robot that stands for AOT_STUCK_LOOK seconds
// makes TF2 look at the doors of the map again (setup_gates.inc). A robot that
// still stands in its spawn room for AOT_STUCK_AFTER seconds without getting
// anywhere is put outside it (stuck_exits.inc). Where AOT_PLACE_KNOWN robots
// were put out before it, it is after AOT_STUCK_STILL seconds: on
// pl_enclosure_final some 30 robots stood 30 seconds each at one spot (#131).
// The leader of a Squad waits for robots that are out of its formation (TF2's
// CTFBotWaitForOutOfPositionSquadMember). Where the way out is one narrow
// place, the formation breaks there: on koth_slime Scouts waited for it until
// they were put out (#154). So a robot that stands for AOT_STUCK_ALONE seconds
// leaves its Squad and walks on by itself, with time to do so before it would
// be put out. A Medic stays: it has someone to heal.
// After AOT_STUCK_MOVES moves that did not help, or when there is no place to
// put it, it is removed so the wave can end. Each use writes a trace line, so
// a test sees it.
//
// A signal robot is not stuck but meant to die as it appears (#143). Some
// missions start their next part with one: 1 health, too small to see, and a
// health drain that kills it. In a spawn room TF2 lets nothing hurt it, so the
// drain does not work there and the wave waited AOT_STUCK_AFTER for each of
// them. It is removed AOT_SIGNAL_AFTER seconds after it appeared.

#define AOT_STUCK_CHECK 1.0
#define AOT_STUCK_AFTER 30.0
// Not stuck while it gets somewhere: it moved this far in AOT_STUCK_STILL s.
#define AOT_STUCK_RADIUS 96.0
#define AOT_STUCK_STILL 10.0
#define AOT_STUCK_LOOK 5.0
#define AOT_STUCK_ALONE 6.0
#define AOT_STUCK_MOVES 2
#define AOT_SIGNAL_AFTER 1.0

float g_NextAotStuckAt;
int g_AotStuckUser[MAXPLAYERS + 1];
float g_AotInSpawnSince[MAXPLAYERS + 1];
float g_AotStuckAnchor[MAXPLAYERS + 1][3];
float g_AotStuckAnchorAt[MAXPLAYERS + 1];
int g_AotStuckMoves[MAXPLAYERS + 1];
// Where robots were put out from on this map (stuck_places.inc); forgotten
// with the places out on the map (ForgetAotFieldPlaces).
ArrayList g_AotStuckPlaces;
bool g_AotStuckWasInSpawn[MAXPLAYERS + 1];
// Told to leave its Squad since it came into the spawn room.
bool g_AotStuckAlone[MAXPLAYERS + 1];
// The map whose first signal robot the log has named.
char g_AotSignalMap[PLATFORM_MAX_PATH];

void ResetAotStuck(int client, int userid)
{
    g_AotStuckUser[client] = userid;
    g_AotInSpawnSince[client] = 0.0;
    g_AotStuckAnchorAt[client] = 0.0;
    g_AotStuckMoves[client] = 0;
    g_AotStuckWasInSpawn[client] = false;
    g_AotStuckAlone[client] = false;
}

// How long a robot has been standing in its spawn room.
float GetAotStandingTime(int client)
{
    if (g_AotStuckUser[client] != GetClientUserId(client) || g_AotStuckAnchorAt[client] <= 0.0)
    {
        return 0.0;
    }
    float time = GetGameTime() - g_AotStuckAnchorAt[client];
    return time > 0.0 ? time : 0.0;
}

// How long a robot may be in its spawn room before it is put out, standing here.
float GetAotStuckWait(const float origin[3])
{
    return IsAotPlaceKnown(g_AotStuckPlaces, FindAotPlace(g_AotStuckPlaces, origin, AOT_STUCK_RADIUS, AOT_STUCK_RADIUS)) ? AOT_STUCK_STILL : AOT_STUCK_AFTER;
}

void TickAotStuckRobots()
{
    if (!AotDue(g_NextAotStuckAt, AOT_STUCK_CHECK))
    {
        return;
    }
    float now = GetGameTime();
    bool watch = g_AotRuntime && GameRules_GetRoundState() == RoundState_RoundRunning;
    if (!watch)
    {
        ForgetAotNavLooks();
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!watch || !IsAotRobot(client))
        {
            g_AotStuckUser[client] = 0;
            continue;
        }
        int userid = GetClientUserId(client);
        if (g_AotStuckUser[client] != userid)
        {
            ResetAotStuck(client, userid);
        }
        float origin[3];
        GetClientAbsOrigin(client, origin);
        if (!TF2_IsPlayerInCondition(client, TFCond_UberchargedHidden))
        {
            if (g_AotStuckWasInSpawn[client])
            {
                RememberAotSpawnExit(client);
            }
            g_AotStuckWasInSpawn[client] = false;
            g_AotStuckAlone[client] = false;
            g_AotInSpawnSince[client] = 0.0;
            continue;
        }
        g_AotStuckWasInSpawn[client] = true;
        // Game time starts again with every map.
        if (g_AotInSpawnSince[client] <= 0.0 || g_AotInSpawnSince[client] > now)
        {
            g_AotInSpawnSince[client] = now;
            g_AotStuckAnchor[client] = origin;
            g_AotStuckAnchorAt[client] = now;
            continue;
        }
        if (now - g_AotInSpawnSince[client] >= AOT_SIGNAL_AFTER && IsAotSignalRobot(client))
        {
            RemoveAotSignalRobot(client);
            continue;
        }
        if (GetVectorDistance(origin, g_AotStuckAnchor[client]) > AOT_STUCK_RADIUS)
        {
            g_AotStuckAnchor[client] = origin;
            g_AotStuckAnchorAt[client] = now;
        }
        else if (now - g_AotStuckAnchorAt[client] >= AOT_STUCK_LOOK)
        {
            LookAotNavAgain();
            if (!g_AotStuckAlone[client] && now - g_AotStuckAnchorAt[client] >= AOT_STUCK_ALONE)
            {
                g_AotStuckAlone[client] = true;
                LeaveAotSquad(client);
            }
        }
        if (now - g_AotInSpawnSince[client] >= GetAotStuckWait(origin) && now - g_AotStuckAnchorAt[client] >= AOT_STUCK_STILL)
        {
            g_AotInSpawnSince[client] = now;
            g_AotStuckAnchorAt[client] = now;
            FreeAotStuckRobot(client);
        }
    }
}

// It waits for nobody now, and nobody follows it.
void LeaveAotSquad(int client)
{
    if (TF2_GetPlayerClass(client) == TFClass_Medic)
    {
        return;
    }
    // Only TF2 knows if it had a Squad, so the trace line comes from the script.
    int traced = g_AotTraceForward != null && g_AotTraceForward.FunctionCount > 0 ? 1 : 0;
    RunAotScript(client, "if(self.IsInASquad()){self.LeaveSquad();if(%d)printl(\"[AOT TRACE] robot_squad_left client=%d\")}", traced, client);
}

bool IsAotSignalRobot(int client)
{
    return IsAotSignalSize(GetEntPropFloat(client, Prop_Send, "m_flModelScale"), GetClientHealth(client));
}

void RemoveAotSignalRobot(int client)
{
    if (!StrEqual(g_AotSignalMap, g_AotMap))
    {
        strcopy(g_AotSignalMap, sizeof(g_AotSignalMap), g_AotMap);
        LogMessage("AOT: %N on %s is a signal of its mission, too small to see and made to die as it appears; AOT removes these from the spawn room (said once for each map)", client, g_AotMap);
    }
    AotTrace("robot_signal", "client=%d", client);
    ForcePlayerSuicide(client);
}

// Out of the spawn room, or gone.
void FreeAotStuckRobot(int client)
{
    float from[3];
    GetClientAbsOrigin(client, from);
    while (g_AotStuckMoves[client] < AOT_STUCK_MOVES)
    {
        int attempt = ++g_AotStuckMoves[client];
        float to[3];
        char via[8];
        if (!FindAotStuckExit(client, attempt - 1, to, via, sizeof(via)))
        {
            continue;
        }
        float still[3];
        TeleportEntity(client, to, NULL_VECTOR, still);
        // Hurtable at once, as a robot that walked out is.
        TF2_RemoveCondition(client, TFCond_UberchargedHidden);
        LogMessage("AOT: %N stood in its spawn room on %s; moved from %.0f %.0f %.0f to %.0f %.0f %.0f (%s, try %d)", client, g_AotMap, from[0], from[1], from[2], to[0], to[1], to[2], via, attempt);
        NoteAotPlace(g_AotStuckPlaces, from, AOT_STUCK_RADIUS, AOT_STUCK_RADIUS);
        AotTrace("robot_unstuck", "client=%d try=%d via=%s from=%.0f,%.0f,%.0f to=%.0f,%.0f,%.0f", client, attempt, via, from[0], from[1], from[2], to[0], to[1], to[2]);
        return;
    }
    LogMessage("AOT: %N stood in its spawn room on %s after %d moves and was removed so the wave can end", client, g_AotMap, AOT_STUCK_MOVES);
    AotTrace("robot_stuck", "client=%d moves=%d x=%.0f y=%.0f z=%.0f", client, AOT_STUCK_MOVES, from[0], from[1], from[2]);
    ForcePlayerSuicide(client);
}
