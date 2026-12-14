// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TEAM_SIDE_INCLUDED
    #endinput
#endif
#define _AOT_TEAM_SIDE_INCLUDED

// AOT: team mode (aot_mode team). All humans play one side together, never
// some on RED and some on BLU:
//   - the humans play RED. BLU stays closed until the wave's robots can play
//     RED themselves: with the humans on BLU and the robots on BLU too, RED
//     would be empty, and filling it with TF2's bots is not Mann vs. Machine;
//   - every team a human asks for (the team menu, "jointeam", autoteam, !blu,
//     !red) means that side; spectator stays open.
// Included from aot.sp.

ConVar g_CvarAotTeamStart;
// The side waiting for the running wave to end; 0 when none.
int g_AotPendingSide;
// The chat line on the side, once per connection.
bool g_AotSideAnnounced[MAXPLAYERS + 1];

void InitAotTeamSide()
{
    g_CvarAotTeamStart = CreateConVar("aot_team_start", "red", "Team mode: the side the humans play when a map loads. Only red for now: BLU opens once the robots can play RED");
    InitAotTeamVote();
}

// A new map: pick the side.
void StartAotTeamSide()
{
    g_AotPendingSide = 0;
    PickAotHumanSide();
}

void ForgetAotTeamSideClient(int client)
{
    g_AotSideAnnounced[client] = false;
}

void PickAotHumanSide()
{
    char start[16];
    g_CvarAotTeamStart.GetString(start, sizeof(start));
    if (!StrEqual(start, "red", false))
    {
        LogMessage("AOT: aot_team_start \"%s\": humans play RED for now (BLU opens once the robots can play RED)", start);
    }
    int side = view_as<int>(TFTeam_Red);
    g_AotHumanSide = side;
    LogMessage("AOT: humans play %s", side == view_as<int>(TFTeam_Blue) ? "BLU" : "RED");
    AotTrace("side", "side=%d start=%s", side, start);
}

// The mode turned to team (or away from it). Called before teams.inc
// moves anyone.
void OnAotTeamSideModeChanged(int oldMode, int newMode)
{
    g_AotPendingSide = 0;
    if (newMode == AOT_MODE_TEAM && oldMode != AOT_MODE_TEAM)
    {
        PickAotHumanSide();
        for (int client = 1; client <= MaxClients; client++)
        {
            g_AotSideAnnounced[client] = false;
        }
    }
}

bool IsAotTeamMode()
{
    return g_AotMode == AOT_MODE_TEAM;
}

void GetAotSideName(int side, char[] name, int maxlen)
{
    strcopy(name, maxlen, side == view_as<int>(TFTeam_Blue) ? "BLU" : "RED");
}

int GetAotOtherSide(int side)
{
    return side == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
}

// ---- Joining --------------------------------------------------------------------

// Team mode: a human asked for a team. Spectator is TF2's own; anything else
// means the humans' side. Returns Plugin_Continue to let TF2 handle it.
Action JoinAotTeamSide(int client, const char[] asked)
{
    if (StrContains(asked, "spec", false) == 0)
    {
        g_AotWantsBlu[client] = false;
        return Plugin_Continue;
    }
    int side = g_AotHumanSide;
    char name[8];
    GetAotSideName(side, name, sizeof(name));
    bool red = StrEqual(asked, "red", false);
    bool blu = StrEqual(asked, "blue", false) || StrEqual(asked, "blu", false);
    if ((red && side != view_as<int>(TFTeam_Red)) || (blu && side != view_as<int>(TFTeam_Blue)))
    {
        PrintToChat(client, "[AOT] All humans play %s this map. Type !side to vote to switch sides.", name);
        AotTrace("side_refused", "client=%d asked=%s", client, asked);
    }
    if (GetClientTeam(client) == side)
    {
        return Plugin_Handled;
    }
    if (side == view_as<int>(TFTeam_Red))
    {
        if (red)
        {
            return Plugin_Continue;
        }
        // TF2's own join, with its RED size check and class menu.
        FakeClientCommandEx(client, "jointeam red");
        return Plugin_Handled;
    }
    MoveAotHumanToBlu(client);
    return Plugin_Handled;
}

// Moves every human on a team to the side; spectators stay.
void MoveAotHumansToSide()
{
    int side = g_AotHumanSide;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotHuman(client))
        {
            continue;
        }
        int team = GetClientTeam(client);
        if (team == side || team < view_as<int>(TFTeam_Red))
        {
            continue;
        }
        if (side == view_as<int>(TFTeam_Blue))
        {
            MoveAotHumanToBlu(client);
        }
        else
        {
            MoveAotHumanToRed(client, "");
        }
    }
}

// ---- The tick -------------------------------------------------------------------

// On the play modes' tick, in team mode (teams_keep.inc).
void TickAotTeamSide()
{
    EndAotCashTouch();
    if (g_AotPendingSide != 0 && !IsAotWaveRunning())
    {
        int side = g_AotPendingSide;
        g_AotPendingSide = 0;
        SwitchAotHumanSide(side);
    }
    // A human the side does not hold: another plugin's move, or a join from
    // before team mode.
    MoveAotHumansToSide();
}

// Switches the side now, or at the end of the running wave.
void RequestAotHumanSide(int side)
{
    if (side == g_AotHumanSide)
    {
        g_AotPendingSide = 0;
        return;
    }
    if (IsAotWaveRunning())
    {
        g_AotPendingSide = side;
        PrintToChatAll("[AOT] The humans switch sides when this wave ends.");
        return;
    }
    SwitchAotHumanSide(side);
}

void SwitchAotHumanSide(int side)
{
    if (side != view_as<int>(TFTeam_Red))
    {
        PrintToChatAll("[AOT] Humans play RED for now: BLU opens once the robots can play RED.");
        return;
    }
    g_AotHumanSide = side;
    char name[8];
    GetAotSideName(side, name, sizeof(name));
    LogMessage("AOT: humans play %s", name);
    AotTrace("side_switch", "side=%d", side);
    PrintToChatAll("[AOT] All humans play RED now: defend against the robots.");
    MoveAotHumansToSide();
}

// ---- The chat line --------------------------------------------------------------

void AnnounceAotHumanSide(int client)
{
    if (!IsAotTeamMode() || g_AotSideAnnounced[client] || !IsAotHuman(client) || !IsAotMvmGame())
    {
        return;
    }
    g_AotSideAnnounced[client] = true;
    PrintToChat(client, "[AOT] All humans play RED this map: defend against the robots.");
}
