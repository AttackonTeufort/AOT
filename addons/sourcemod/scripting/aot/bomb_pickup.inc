// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BOMB_PICKUP_INCLUDED
    #endinput
#endif
#define _AOT_BOMB_PICKUP_INCLUDED

// AOT: who on BLU may pick up the bomb (or RED's intel on an AOT CTF map),
// and which flag a human carries. TF2 lets a BLU human pick both up by
// itself: in Mann vs. Machine CCaptureFlag::FlagTouch (Valve's
// entity_capture_flag.cpp) skips every pickup rule, and PickUp only does more
// for bots (their flag target); its RED voice lines and HUD reset are for
// any carrier. Between waves, though, nobody on BLU picks anything up (the
// bomb would wait in a human's hands for the next wave), and the same rule
// keeps BLU humans off capture areas (blu_rules.inc).
// RED never carries a flag in Mann vs. Machine: an mvm_ map's bomb refuses
// them by its type, but that same skip of the rules would hand BLU's intel
// on an AOT CTF map to any RED player who walks over it. So no RED player
// touches a flag at all while the mode is on, which also keeps RED from
// sending their own dropped intel home on a server with
// tf_flag_return_on_touch (a robot's dropped bomb stays where it fell).
// Reversed (robot_team.inc) the sides swap: the defenders are on BLU, and
// no BLU player touches a flag, while RED's robots carry BLU's intel.
// Included from aot.sp.

// teamplay_flag_event types.
#define AOT_FLAGEVENT_PICKUP 1
#define AOT_FLAGEVENT_CAPTURE 2
#define AOT_FLAGEVENT_DROPPED 4

float g_AotPickupBlockTraceAt[MAXPLAYERS + 1];

// Every flag as it is made (modes.inc), on the map and after a restart.
void HandleAotBombFlagEntity(int entity, const char[] classname)
{
    if (StrEqual(classname, "item_teamflag"))
    {
        SDKHook(entity, SDKHook_Touch, OnAotPickupFlagTouch);
    }
}

public Action OnAotPickupFlagTouch(int flag, int other)
{
    NoteAotSizeBeforeFlag(other);
    bool red = IsAotClient(other) && GetClientTeam(other) == GetAotDefendTeam() && IsAotMvmGame();
    // For BLU, only the flags BLU carries; BLU's own intel does nothing on a
    // touch.
    if (!red && (!IsAotBluHumanBetweenWaves(other) || !IsAotRobotGoalFlag(flag)))
    {
        return Plugin_Continue;
    }
    // The touch comes every frame; a test needs one line now and then.
    if (AotDue(g_AotPickupBlockTraceAt[other], 1.0))
    {
        AotTrace("pickup_blocked", "client=%d flag=%d team=%s", other, flag, red ? "red" : "blu");
    }
    return Plugin_Handled;
}

// A human on BLU while no wave runs: the time BLU humans touch nothing.
bool IsAotBluHumanBetweenWaves(int client)
{
    return IsAotBluHuman(client) && IsAotMvmGame() && !IsAotWaveRunning();
}

// ---- The carried flag ---------------------------------------------------------

// The bomb or RED intel this client carries, or -1. AOT's robot marker is
// never carried (objective.inc).
int GetAotCarriedGoalFlag(int client)
{
    int flag = GetEntPropEnt(client, Prop_Send, "m_hItem");
    if (flag <= MaxClients || !IsValidEntity(flag) || !HasEntProp(flag, Prop_Send, "m_nFlagStatus"))
    {
        return -1;
    }
    return IsAotRobotGoalFlag(flag) ? flag : -1;
}

bool IsAotGiant(int client)
{
    return GetEntProp(client, Prop_Send, "m_bIsMiniBoss") != 0;
}
