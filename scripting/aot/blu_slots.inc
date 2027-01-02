// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_SLOTS_INCLUDED
    #endinput
#endif
#define _AOT_BLU_SLOTS_INCLUDED

// AOT: room for the robots when humans play on BLU. A wave spawns robots
// only while BLU's player count plus the robots it wants stays within
// tf_mvm_max_invaders (CWaveSpawnPopulator::Update, CMissionPopulator), and
// TF2 counts everyone on BLU, so each BLU human would take a robot's place
// and the wave would field fewer robots at a time. AOT raises the limit by
// the number of BLU humans, as far as the server has client slots for the
// robots, and gives the server its own value back when no human is on BLU,
// at every map start, at map end and when the plugin unloads.
// Reversed (robot_team.inc), the robots play RED, where TF2 does not count
// them at all: the wave would spawn robot after robot. There the limit is
// lowered by the robots on RED, so BLU's count plus RED's robots stays within
// it, and robots waiting on spectator are never over it (TF2 kicks those,
// CTFBotSpawner::Spawn).
// Included from aot.sp.

ConVar g_CvarAotMaxInvaders;
// The server's own tf_mvm_max_invaders while AOT has raised it; -1 when AOT
// has not changed it.
int g_AotServerMaxInvaders = -1;
bool g_AotSettingMaxInvaders;

void InitAotBluSlots()
{
    g_CvarAotMaxInvaders = FindConVar("tf_mvm_max_invaders");
    g_CvarAotMaxInvaders.AddChangeHook(OnAotMaxInvadersChanged);
}

// A server config or an admin that sets the cvar sets the server's value.
public void OnAotMaxInvadersChanged(ConVar convar, const char[] oldValue, const char[] newValue)
{
    if (!g_AotSettingMaxInvaders && g_AotServerMaxInvaders != -1)
    {
        g_AotServerMaxInvaders = StringToInt(newValue);
        UpdateAotRobotSlots();
    }
}

// On the play modes' tick and after every team move.
void UpdateAotRobotSlots()
{
    int humans = IsAotMvmGame() ? CountAotHumans(view_as<int>(TFTeam_Blue)) : 0;
    bool reversed = IsAotRobotsRed() && IsAotMvmGame();
    if (humans == 0 && !reversed)
    {
        RestoreAotRobotSlots();
        return;
    }
    if (g_AotServerMaxInvaders == -1)
    {
        g_AotServerMaxInvaders = g_CvarAotMaxInvaders.IntValue;
    }
    int base = g_AotServerMaxInvaders;
    // Robots need client slots: those of players not on BLU (RED, spectators,
    // SourceTV, anyone still connecting) are not theirs.
    // Reversed, the robots on RED are robots too.
    int taken;
    int redRobots;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientConnected(client))
        {
            continue;
        }
        bool bot = IsClientInGame(client) && IsFakeClient(client) && !g_AotTestHuman[client] && !IsClientSourceTV(client) && !IsClientReplay(client);
        bool red = bot && GetClientTeam(client) == view_as<int>(TFTeam_Red);
        if (red && reversed)
        {
            redRobots++;
        }
        if (!(bot && (!red || reversed)) && !IsAotBluHuman(client))
        {
            taken++;
        }
    }
    int limit = base + humans;
    int room = MaxClients - taken;
    if (limit > room)
    {
        limit = room > base ? room : base;
    }
    limit -= redRobots;
    SetAotMaxInvaders(limit > 0 ? limit : 0, base, humans);
}

void RestoreAotRobotSlots()
{
    if (g_AotServerMaxInvaders == -1)
    {
        return;
    }
    int base = g_AotServerMaxInvaders;
    SetAotMaxInvaders(base, base, 0);
    g_AotServerMaxInvaders = -1;
}

void SetAotMaxInvaders(int limit, int base, int humans)
{
    if (g_CvarAotMaxInvaders.IntValue == limit)
    {
        return;
    }
    g_AotSettingMaxInvaders = true;
    g_CvarAotMaxInvaders.SetInt(limit, false, false);
    g_AotSettingMaxInvaders = false;
    AotTrace("robot_slots", "max=%d base=%d blu_humans=%d", limit, base, humans);
}
