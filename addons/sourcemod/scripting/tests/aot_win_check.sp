// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <tf2_stocks>

// The win check (tools/win-check.ts, #94): ordinary TF2 bots play a map and
// each side is made to win a round, again and again, while the server has to
// stay up. When a round is won, TF2's bots on the winning side go looking for
// the other side and ask TF2's navigation mesh for the exits of its spawn room
// (CTFNavMesh::CollectSpawnRoomThresholdAreas); two servers crashed there.
//
// The plugin uses nothing of AOT's, so the same check runs with any release
// and on a server without AOT. Lines it prints:
//   [WINCHECK] WIN n=<which> team=<red|blu> wave=<0|1> red=<alive> blu=<alive>
//       just before that side wins; wave: the round or wave was started by hand
//   [WINCHECK] WON n=<which> team=<winner> as TF2 announced it
//   [WINCHECK] DONE map=<map> asked=<wins asked> won=<rounds won>
// The counts of the mesh and the spawn points come from
// scripts/vscripts/aot_win_check.nut, which the tool installs.

// Seconds after the map's start before the bots join.
#define BOTS_AFTER 30
// Seconds from one win to the next: the win's own 5 to 15 s, the new round, and
// the seconds the mesh takes to look at the new round's spawn rooms.
#define WIN_EVERY 40
// The round or wave is started this long before a win that asks for it.
#define START_BEFORE 18
#define WINS 8

int g_Ticks;
int g_Asked;
int g_Won;

public Plugin myinfo =
{
    name = "AOT win check",
    author = "AOT contributors",
    description = "Rounds won by ordinary bots, over and over",
    version = "1",
    url = ""
};

public void OnPluginStart()
{
    HookEvent("teamplay_round_win", Event_RoundWin);
}

public void OnMapStart()
{
    g_Ticks = 0;
    g_Asked = 0;
    g_Won = 0;
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void Event_RoundWin(Event event, const char[] name, bool dontBroadcast)
{
    g_Won++;
    PrintToServer("[WINCHECK] WON n=%d team=%s", g_Asked, event.GetInt("team") == view_as<int>(TFTeam_Red) ? "red" : "blu");
}

public Action Timer_Tick(Handle timer)
{
    g_Ticks++;
    if (g_Ticks < BOTS_AFTER)
    {
        return Plugin_Continue;
    }
    if (g_Ticks == BOTS_AFTER)
    {
        ServerCommand("mp_idledealmethod 0; mp_autoteambalance 0; mp_teams_unbalance_limit 0; mp_waitingforplayers_cancel 1");
        ServerCommand("tf_bot_add 5 red noquota; tf_bot_add 5 blue noquota");
        return Plugin_Continue;
    }
    int left = WIN_EVERY - (g_Ticks - BOTS_AFTER) % WIN_EVERY;
    // The second half of the wins comes in a round or wave that runs.
    bool started = g_Asked >= WINS / 2;
    if (started && g_Asked < WINS && left == START_BEFORE)
    {
        GameRules_SetPropFloat("m_flRestartRoundTime", GetGameTime());
    }
    if (left == 2)
    {
        ServerCommand("script_execute aot_win_check");
    }
    if (left != 1)
    {
        return Plugin_Continue;
    }
    if (g_Asked >= WINS)
    {
        char map[PLATFORM_MAX_PATH];
        GetCurrentMap(map, sizeof(map));
        PrintToServer("[WINCHECK] DONE map=%s asked=%d won=%d", map, g_Asked, g_Won);
        return Plugin_Stop;
    }
    TFTeam team = g_Asked % 2 == 0 ? TFTeam_Red : TFTeam_Blue;
    g_Asked++;
    PrintToServer("[WINCHECK] WIN n=%d team=%s wave=%d red=%d blu=%d", g_Asked, team == TFTeam_Red ? "red" : "blu", started,
        CountAlive(TFTeam_Red), CountAlive(TFTeam_Blue));
    ForceWin(team);
    return Plugin_Continue;
}

int CountAlive(TFTeam team)
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsPlayerAlive(client) && TF2_GetClientTeam(client) == team)
        {
            count++;
        }
    }
    return count;
}

// The way a map ends its round: TF2's own game_round_win.
void ForceWin(TFTeam team)
{
    int win = CreateEntityByName("game_round_win");
    if (win == -1)
    {
        PrintToServer("[WINCHECK] no game_round_win could be made");
        return;
    }
    DispatchKeyValue(win, "force_map_reset", "1");
    DispatchKeyValue(win, "switch_teams", "0");
    DispatchSpawn(win);
    SetVariantInt(view_as<int>(team));
    AcceptEntityInput(win, "SetTeam");
    AcceptEntityInput(win, "RoundWin");
    RemoveEntity(win);
}
