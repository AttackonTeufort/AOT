// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TEAM_PORTRAIT_INCLUDED
    #endinput
#endif
#define _AOT_TEAM_PORTRAIT_INCLUDED

// AOT: a human who moves between RED and BLU keeps the old team's colours on
// the ready panel's class portrait. TF2's panel (CTFPlayerPanel::Update,
// client side) picks a red or blue portrait only when the card's player or
// class changes. A human's own panel lists their team, so one who moves
// keeps the same card when they sit at the same place in both teams' lists,
// and their class stays the same across the move: the card keeps the old
// team's portrait under the new team's border.
// The fix: for a moment after the move, the scoreboard's class of that
// player (tf_player_manager, m_iPlayerClass) reads "no class", then the real
// class again, and every client redraws the card in the new team's colours.
// TF2 writes that class every 0.1 s (CTFPlayerResource::UpdateConnectedPlayer),
// so AOT writes over it after each of those writes.
// Included from aot.sp.

// How long the class reads "no class": a few of the clients' updates.
#define AOT_PORTRAIT_REDRAW 0.5

float g_AotPortraitUntil[MAXPLAYERS + 1];

void InitAotPortraits()
{
    HookEvent("player_team", OnAotPortraitTeam);
}

void ForgetAotPortraitClient(int client)
{
    g_AotPortraitUntil[client] = 0.0;
}

// Every entity as it is made (modes.inc).
void HandleAotPortraitEntity(int entity, const char[] classname)
{
    if (StrEqual(classname, "tf_player_manager"))
    {
        SDKHook(entity, SDKHook_ThinkPost, OnAotPlayerManagerThinkPost);
    }
}

public void OnAotPortraitTeam(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    int oldTeam = event.GetInt("oldteam");
    int team = event.GetInt("team");
    if (!IsAotHuman(client) || event.GetBool("disconnect") || oldTeam == team || oldTeam < view_as<int>(TFTeam_Red) || team < view_as<int>(TFTeam_Red))
    {
        return;
    }
    g_AotPortraitUntil[client] = GetGameTime() + AOT_PORTRAIT_REDRAW;
    AotTrace("portrait_redraw", "client=%d from=%d to=%d", client, oldTeam, team);
}

public void OnAotPlayerManagerThinkPost(int manager)
{
    float now = GetGameTime();
    for (int client = 1; client <= MaxClients; client++)
    {
        if (g_AotPortraitUntil[client] == 0.0)
        {
            continue;
        }
        // A map change resets the game's clock.
        if (g_AotPortraitUntil[client] < now || g_AotPortraitUntil[client] > now + AOT_PORTRAIT_REDRAW || !IsClientInGame(client))
        {
            g_AotPortraitUntil[client] = 0.0;
            continue;
        }
        SetEntProp(manager, Prop_Send, "m_iPlayerClass", view_as<int>(TFClass_Unknown), _, client);
    }
}
