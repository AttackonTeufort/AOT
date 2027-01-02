// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ANNOUNCER_INCLUDED
    #endinput
#endif
#define _AOT_ANNOUNCER_INCLUDED

// AOT: the Mann vs. Machine announcer with the humans attacking as BLU
// (blu_attack.inc, #75). TF2's lines take the humans for RED, defending a
// hatch, and here they are BLU and the robots are RED:
//   - "Announcer.MVM_All_Dead" ("don't all die at once") is the client's own:
//     on player_death in a running wave, when no other connected player of
//     the victim's team is alive and that team is RED (ClientModeTFNormal::
//     FireGameEvent, clientmode_tf.cpp), the client plays it. With the robots
//     on RED, killing the last robots made the humans hear it. AOT points the
//     event's victim_entindex at nobody (0) for a robot that dies with fewer
//     than two other robots alive, so the client's check finds no team; the
//     kill feed reads the userid and is not touched. When the last living BLU
//     human dies, AOT plays the line to BLU instead, which is what it means;
//   - the hatch alerts the server broadcasts (a Tank or a bomb near the hatch,
//     deploying, planted, a Tank halfway) are about the humans' own Tank and
//     bomb here, so they stay silent.
// Every other line plays as before, and with RED's humans defending nothing
// changes. aot_blu_announcer 0 turns it off.
// Included from aot.sp.

// TF_DEATH_FEIGN_DEATH: a Dead Ringer's fake death.
#define AOT_DEATH_FEIGN 32

ConVar g_CvarAotBluAnnouncer;

// Server lines that speak of the humans' hatch: the humans attack it here.
static const char g_AotBluMutedLines[][] =
{
    "Announcer.MVM_Tank_Alert_Near_Hatch",
    "Announcer.MVM_Tank_Alert_Deploying",
    "Announcer.MVM_Tank_Alert_Halfway",
    "Announcer.MVM_Tank_Alert_Halfway_Multiple",
    "Announcer.MVM_Tank_Planted",
    "Announcer.MVM_Bomb_Alert_Near_Hatch",
    "Announcer.MVM_Bomb_Alert_Deploying",
    "Announcer.MVM_Robots_Planted",
};

void InitAotAnnouncer()
{
    g_CvarAotBluAnnouncer = CreateConVar("aot_blu_announcer", "1", "With the humans attacking as BLU: keep the Mann vs. Machine announcer from lines meant for RED's humans (the all-dead line on the robots, the hatch alerts)", _, true, 0.0, true, 1.0);
    HookEvent("player_death", OnAotAnnouncerDeath, EventHookMode_Pre);
    HookEvent("teamplay_broadcast_audio", OnAotAnnouncerAudio, EventHookMode_Pre);
}

bool IsAotBluAnnouncerWanted()
{
    return g_CvarAotBluAnnouncer.BoolValue && IsAotBluAttack() && IsAotMvmGame();
}

public Action OnAotAnnouncerDeath(Event event, const char[] name, bool dontBroadcast)
{
    if (!IsAotBluAnnouncerWanted() || !IsAotWaveRunning() || (event.GetInt("death_flags") & AOT_DEATH_FEIGN))
    {
        return Plugin_Continue;
    }
    int victim = GetClientOfUserId(event.GetInt("userid"));
    if (!IsAotClient(victim))
    {
        return Plugin_Continue;
    }
    int team = GetClientTeam(victim);
    if (team == GetAotRobotTeam())
    {
        // Two left alive covers a client that has not seen the other one die.
        int alive = CountAotAliveOnTeam(team, victim);
        if (alive < 2 && event.GetInt("victim_entindex") != 0)
        {
            event.SetInt("victim_entindex", 0);
            AotTrace("aot_announcer", "line=all_dead victim=%d robots_alive=%d result=silenced", victim, alive);
        }
        return Plugin_Continue;
    }
    if (IsAotBluHuman(victim) && CountAotAliveOnTeam(team, victim) == 0)
    {
        RequestFrame(Frame_AotBluAllDead, GetAotWave());
    }
    return Plugin_Continue;
}

// Out of the death's own event: every BLU human is dead.
public void Frame_AotBluAllDead(any wave)
{
    if (!IsAotBluAnnouncerWanted() || !IsAotWaveRunning() || GetAotWave() != wave || CountAotAliveOnTeam(view_as<int>(TFTeam_Blue), 0) > 0)
    {
        return;
    }
    Event event = CreateEvent("teamplay_broadcast_audio", true);
    if (event == null)
    {
        return;
    }
    event.SetInt("team", view_as<int>(TFTeam_Blue));
    event.SetString("sound", "Announcer.MVM_All_Dead");
    event.SetInt("additional_flags", 0);
    event.Fire();
    AotTrace("aot_announcer", "line=all_dead team=blu result=played");
}

public Action OnAotAnnouncerAudio(Event event, const char[] name, bool dontBroadcast)
{
    if (!IsAotBluAnnouncerWanted())
    {
        return Plugin_Continue;
    }
    char sound[64];
    event.GetString("sound", sound, sizeof(sound));
    for (int index = 0; index < sizeof(g_AotBluMutedLines); index++)
    {
        if (StrEqual(sound, g_AotBluMutedLines[index], false))
        {
            event.BroadcastDisabled = true;
            AotTrace("aot_announcer", "line=%s result=silenced", sound);
            break;
        }
    }
    return Plugin_Continue;
}

// Living players on a team, the one left out not counted.
int CountAotAliveOnTeam(int team, int leaveOut)
{
    int alive;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (client != leaveOut && IsClientInGame(client) && GetClientTeam(client) == team && IsPlayerAlive(client))
        {
            alive++;
        }
    }
    return alive;
}
