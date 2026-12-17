// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ROBOT_GATEBOTS_INCLUDED
    #endinput
#endif
#define _AOT_ROBOT_GATEBOTS_INCLUDED

// AOT: TF2's gate robots on normal maps.
// Included from aot.sp.
//
// The gate robots of robot_gatebot.pop (T_TFGateBot_*, used by TF2's
// Mannhattan missions, the Upward mission and several 666 templates) skip the
// bomb ("IgnoreFlag") and push to their team's capture zone ("BehaviorModifiers
// push": TF2's CTFBotPushToCapturePoint, which knows no control points). On
// Mannhattan the way to that zone leads over the gates. Once the gates have
// fallen the map switches every robot to RevertGateBotsBehavior: an ordinary
// robot that goes for the bomb, its hat light off.
// On AOT (owner, Dec 2026: gate robots should work as on Mannhattan). "BLU"
// below is the robots' team: RED on a reversed map (robot_team.inc), where
// TF2's CollectCapturePoints follows the robot's own team.
//   - a control point or King of the Hill map while BLU still has a point to
//     take: the gate robots keep their gate behaviour and go for the points,
//     beside the robots that follow the marker to them (objective.inc). Such a
//     map has no capture zone, and with no zone and no flag to fetch TF2's gate
//     robot stands where it is until it sees a merc: every gate robot waited in
//     its spawn room, where nothing can hurt it, until stuck.inc moved it half
//     a minute later (#15). So here "IgnoreFlag" is taken off it and it walks
//     to AOT's marker, which is on the point; hat, items and the rest stay.
//     While BLU's points are only locked they keep this for up to
//     AOT_GATEBOT_LOCKED_WAIT;
//   - once no point is left for BLU, and from the start on CTF and payload
//     maps (a payload point is taken by the cart, not by standing on it),
//     every robot is switched to RevertGateBotsBehavior as Mannhattan does, so
//     no gate robot stands in its spawn room with nothing to go for.
// The switch goes through TF2's point_populator_interface: the default for
// robots spawned from then on (ChangeDefaultEventAttributes) and once for the
// robots already out (ChangeBotAttributes, which gives a robot its items
// again). A robot whose template has no such attributes keeps its own. Each
// wave starts with the gate behaviour again, since every wave starts with the
// map's own points (map_rules.inc).

#define AOT_GATEBOT_ATTRIBUTES "RevertGateBotsBehavior"
#define AOT_GATEBOT_DEFAULT "Default"
// The tag TF2's gate robots carry while they go for the gates.
#define AOT_GATEBOT_TAG "bot_gatebot"
// Seconds the gate robots stay gate robots while BLU's points are only locked
// (a setup time, a point that opens after another).
#define AOT_GATEBOT_LOCKED_WAIT 30.0
#define AOT_GATE_NONE 0
#define AOT_GATE_OPEN 1
#define AOT_GATE_LOCKED 2
// The objective resource's points per team, AOT_MAX_POINTS of map_rules.inc
// (included after this file).
#define AOT_GATE_MAX_POINTS 8

// TF2 removes the interface at a round restart; a new one is made then.
int g_AotPopulatorInterface = INVALID_ENT_REFERENCE;
// This wave's robots were switched to the bomb.
bool g_AotGateBotsReverted;
// This wave's "go for the points" line was logged.
bool g_AotGateBotsAnnounced;
// When this wave's points for BLU were first seen all locked, or 0.0.
float g_AotGateBotsLockedSince;
// This robot was sent to the marker since it spawned.
bool g_AotGateBotSent[MAXPLAYERS + 1];

void InitAotGateBots()
{
    HookEvent("mvm_begin_wave", OnAotGateBotsWaveBegin, EventHookMode_PostNoCopy);
    HookEvent("player_spawn", OnAotGateBotSpawn);
    CreateTimer(1.0, Timer_AotGateBotsTick, _, TIMER_REPEAT);
}

public void OnAotGateBotsWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    if (!g_AotRuntime)
    {
        return;
    }
    // The gate behaviour back for this wave. AOT puts the map's points back
    // as the wave begins (map_rules.inc), so whether there is one for BLU is
    // first asked a second later, by the tick below.
    g_AotGateBotsReverted = false;
    g_AotGateBotsAnnounced = false;
    g_AotGateBotsLockedSince = 0.0;
    SendAotGateBotInput("ChangeDefaultEventAttributes", AOT_GATEBOT_DEFAULT);
}

public void OnAotGateBotSpawn(Event event, const char[] name, bool dontBroadcast)
{
    g_AotGateBotSent[GetClientOfUserId(event.GetInt("userid"))] = false;
}

// Once a life: the gate robots among the robots may fetch a flag, so they walk
// to the marker on the point. TF2 gives a robot its attributes and tags right
// after player_spawn, in the same frame, so the next tick finds them. Only
// VScript reaches them.
void SendAotGateBotsToMarker()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (g_AotGateBotSent[client] || !IsAotRobot(client))
        {
            continue;
        }
        g_AotGateBotSent[client] = true;
        RunAotScript(client, "if(self.HasBotTag(\"%s\"))self.RemoveBotAttribute(Constants.FTFBotAttributeType.IGNORE_FLAG)", AOT_GATEBOT_TAG);
    }
}

// Every second in a wave: with no point for BLU (none on this map, or the last
// one taken or locked away) the robots are switched, as Mannhattan's last gate
// does.
public Action Timer_AotGateBotsTick(Handle timer)
{
    if (!g_AotRuntime || g_AotGateBotsReverted || !IsAotWaveRunning())
    {
        return Plugin_Continue;
    }
    int gate = GetAotGateForBlu();
    if (gate != AOT_GATE_NONE)
    {
        SendAotGateBotsToMarker();
    }
    if (gate == AOT_GATE_LOCKED)
    {
        float now = GetGameTime();
        if (g_AotGateBotsLockedSince <= 0.0)
        {
            g_AotGateBotsLockedSince = now;
        }
        if (now - g_AotGateBotsLockedSince < AOT_GATEBOT_LOCKED_WAIT)
        {
            return Plugin_Continue;
        }
        RevertAotGateBots("the robots' points stayed locked");
        return Plugin_Continue;
    }
    g_AotGateBotsLockedSince = 0.0;
    if (gate == AOT_GATE_OPEN)
    {
        if (!g_AotGateBotsAnnounced)
        {
            g_AotGateBotsAnnounced = true;
            LogMessage("AOT: gate robots go for the control points on %s", g_AotMap);
            AotTrace("robot_gatebots", "mode=gates");
        }
        return Plugin_Continue;
    }
    RevertAotGateBots(g_AotGateBotsAnnounced ? "the last point for the robots is gone" : "no point for the robots on this map");
    return Plugin_Continue;
}

void RevertAotGateBots(const char[] why)
{
    g_AotGateBotsReverted = true;
    SendAotGateBotInput("ChangeDefaultEventAttributes", AOT_GATEBOT_ATTRIBUTES);
    SendAotGateBotInput("ChangeBotAttributes", AOT_GATEBOT_ATTRIBUTES);
    LogMessage("AOT: gate robots on %s go for the bomb (%s)", g_AotMap, why);
    AotTrace("robot_gatebots", "mode=bomb why=%s", why);
}

// blu_guard.inc keeps ChangeBotAttributes away from the humans.
void SendAotGateBotInput(const char[] input, const char[] attributes)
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
        g_AotPopulatorInterface = AotEntRef(entity);
    }
    SetVariantString(attributes);
    AcceptEntityInput(entity, input);
}

// AOT_GATE_OPEN with a control point BLU may take now, as TF2's
// CollectCapturePoints sees it: not BLU's, BLU can capture it, and not locked
// (a King of the Hill map's one point counts while locked, as there).
// AOT_GATE_LOCKED when BLU's points are there but locked for now.
// AOT_GATE_NONE on a payload map or with no point left for BLU.
int GetAotGateForBlu()
{
    if (FindEntityByClassname(-1, "team_train_watcher") != -1)
    {
        return AOT_GATE_NONE;
    }
    int resource = GetAotObjectiveResource();
    if (resource == -1)
    {
        return AOT_GATE_NONE;
    }
    int found = AOT_GATE_NONE;
    int count = GetEntProp(resource, Prop_Send, "m_iNumControlPoints");
    for (int index = 0; index < count && index < AOT_GATE_MAX_POINTS; index++)
    {
        if (GetEntProp(resource, Prop_Send, "m_iOwner", _, index) == GetAotRobotTeam())
        {
            continue;
        }
        if (!GetEntProp(resource, Prop_Send, "m_bTeamCanCap", _, index + GetAotRobotTeam() * AOT_GATE_MAX_POINTS))
        {
            continue;
        }
        if (count > 1 && GetEntProp(resource, Prop_Send, "m_bCPLocked", _, index))
        {
            found = AOT_GATE_LOCKED;
            continue;
        }
        return AOT_GATE_OPEN;
    }
    return found;
}
