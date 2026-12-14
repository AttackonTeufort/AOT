// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ROBOT_GATEBOTS_INCLUDED
    #endinput
#endif
#define _AOT_ROBOT_GATEBOTS_INCLUDED

// AOT: TF2's gate robots on a map with no gates.
// Included from aot.sp.
//
// The gate robots of robot_gatebot.pop (T_TFGateBot_*, used by TF2's
// Mannhattan missions, the Upward mission and several 666 templates) are made
// for Mannhattan: they ignore the bomb ("IgnoreFlag") and capture the map's
// gate points. An AOT map has no gates, so they found nothing to go for and
// stood in their spawn room, where they cannot be hurt, until stuck.inc
// removed them. Every gate template has the attributes Mannhattan gives its
// gate robots once the gates have fallen, RevertGateBotsBehavior: an ordinary
// robot that goes for the bomb, here the robots' marker. On an AOT map every
// robot is spawned with them (TF2's point_populator_interface,
// ChangeDefaultEventAttributes); a robot whose template has no such
// attributes spawns with its own, as before. Set as each wave begins, since a
// new mission or a lost wave sets the default back.

#define AOT_GATEBOT_ATTRIBUTES "RevertGateBotsBehavior"
// Seconds after a wave begins to switch the robots already out.
#define AOT_GATEBOT_LATE 1.0

// TF2 removes the interface at a round restart; a new one is made then.
int g_AotPopulatorInterface = INVALID_ENT_REFERENCE;

void InitAotGateBots()
{
    HookEvent("mvm_begin_wave", OnAotGateBotsWaveBegin, EventHookMode_PostNoCopy);
}

public void OnAotGateBotsWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    if (!g_AotRuntime)
    {
        return;
    }
    SetAotGateBotDefaults(false);
    CreateTimer(AOT_GATEBOT_LATE, Timer_AotGateBotsLate, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_AotGateBotsLate(Handle timer)
{
    if (g_AotRuntime)
    {
        SetAotGateBotDefaults(true);
    }
    return Plugin_Stop;
}

// The robots spawned from now on, and with robotsOut those already out (once
// per wave: the input gives a robot its items again). blu_guard.inc keeps
// ChangeBotAttributes away from BLU humans.
void SetAotGateBotDefaults(bool robotsOut)
{
    int entity = EntRefToEntIndex(g_AotPopulatorInterface);
    if (entity == INVALID_ENT_REFERENCE)
    {
        entity = CreateEntityByName("point_populator_interface");
        if (entity == -1 || !DispatchSpawn(entity))
        {
            LogError("AOT could not create a point_populator_interface on %s", g_AotMap);
            return;
        }
        g_AotPopulatorInterface = EntIndexToEntRef(entity);
    }
    SetVariantString(AOT_GATEBOT_ATTRIBUTES);
    AcceptEntityInput(entity, "ChangeDefaultEventAttributes");
    if (robotsOut)
    {
        SetVariantString(AOT_GATEBOT_ATTRIBUTES);
        AcceptEntityInput(entity, "ChangeBotAttributes");
    }
    AotTrace("robot_gatebots", "attributes=%s robots_out=%d", AOT_GATEBOT_ATTRIBUTES, robotsOut);
}
