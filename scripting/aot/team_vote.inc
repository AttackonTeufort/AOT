// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TEAM_VOTE_INCLUDED
    #endinput
#endif
#define _AOT_TEAM_VOTE_INCLUDED

// AOT: switching the humans' side in team mode (team_side.inc).
// Included from aot.sp.
//
//   sm_side                  players (!side): a yes/no vote to switch sides, between waves
//   sm_aot_side [red|blu]    admin (change-map flag): the side now, or switch to it
//
// An admin's !side switches at once. A vote that passes while a wave started
// meanwhile switches when that wave ends. The mission goes on at its wave
// (side_live.inc), except where the map has to load again (map_swap.inc).

#define AOT_SIDE_VOTE_TIME 20

ConVar g_CvarAotTeamVote;
ConVar g_CvarAotTeamVotePercent;

void InitAotTeamVote()
{
    g_CvarAotTeamVote = CreateConVar("aot_team_vote", "1", "Team mode: players may vote to switch the humans' side between waves (!side); admins always switch at once", _, true, 0.0, true, 1.0);
    g_CvarAotTeamVotePercent = CreateConVar("aot_team_vote_percent", "0.6", "Share of yes votes, of those who voted, a side vote needs to pass", _, true, 0.0, true, 1.0);
    RegConsoleCmd("sm_side", Command_AotSide, "Team mode: vote to switch the side all humans play (between waves)");
    RegAdminCmd("sm_aot_side", Command_AotSetSide, ADMFLAG_CHANGEMAP, "sm_aot_side [red|blu]: the side all humans play in team mode, or switch it now");
}

int ParseAotSide(const char[] value)
{
    if (StrEqual(value, "red", false))
    {
        return view_as<int>(TFTeam_Red);
    }
    if (StrEqual(value, "blu", false) || StrEqual(value, "blue", false))
    {
        return view_as<int>(TFTeam_Blue);
    }
    return 0;
}

public Action Command_AotSetSide(int client, int args)
{
    char name[8];
    GetAotSideName(g_AotHumanSide, name, sizeof(name));
    if (!IsAotTeamMode())
    {
        AotDevPrint(client, "Humans pick their own team: aot_mode is not team");
        return AotDevDone(client);
    }
    if (args < 1)
    {
        AotDevPrint(client, "Humans play %s. Usage: sm_aot_side <red|blu>", name);
        return AotDevDone(client);
    }
    char value[8];
    GetCmdArg(1, value, sizeof(value));
    int side = ParseAotSide(value);
    if (side == 0)
    {
        AotDevPrint(client, "%s is not red or blu", value);
    }
    else if (side == g_AotHumanSide)
    {
        AotDevPrint(client, "Humans play %s already", name);
    }
    else if (side == view_as<int>(TFTeam_Blue) && !IsAotMapSwappable())
    {
        AotDevPrint(client, "Humans play RED on this map: it is made for robots on BLU");
    }
    else
    {
        bool live = CanAotSwitchLive(side);
        RequestAotHumanSide(side);
        GetAotSideName(side, name, sizeof(name));
        if (IsAotWaveRunning())
        {
            AotDevPrint(client, "Humans play %s when this wave ends", name);
        }
        else if (live)
        {
            AotDevPrint(client, "Humans play %s: the round restarts and the mission goes on at wave %d", name, GetAotWave());
        }
        else
        {
            AotDevPrint(client, "Humans play %s: the map loads again in 5 seconds", name);
        }
    }
    return AotDevDone(client);
}

public Action Command_AotSide(int client, int args)
{
    if (client == 0)
    {
        ReplyToCommand(client, "[AOT] !side is for players; the server uses sm_aot_side");
        return Plugin_Handled;
    }
    if (!IsAotTeamMode() || !IsAotMvmGame())
    {
        ReplyToCommand(client, "[AOT] Each human picks a team here; !side works when all humans play one side (aot_mode team).");
        return Plugin_Handled;
    }
    int side = GetAotOtherSide(g_AotHumanSide);
    char name[8];
    GetAotSideName(side, name, sizeof(name));
    if (side == view_as<int>(TFTeam_Blue) && !IsAotMapSwappable())
    {
        PrintToChat(client, "[AOT] Humans play RED on this map: it is made for robots on BLU.");
    }
    else if (g_AotPendingSide == side)
    {
        PrintToChat(client, "[AOT] The humans switch to %s when this wave ends.", name);
    }
    else if (CheckCommandAccess(client, "sm_aot_side", ADMFLAG_CHANGEMAP))
    {
        PrintToChatAll("[AOT] %N switched the humans to %s.", client, name);
        RequestAotHumanSide(side);
    }
    else
    {
        StartAotSideVote(client, side);
    }
    return Plugin_Handled;
}

void StartAotSideVote(int client, int side)
{
    int delay = CheckVoteDelay();
    if (!g_CvarAotTeamVote.BoolValue)
    {
        PrintToChat(client, "[AOT] Side votes are off on this server.");
    }
    else if (IsAotWaveRunning())
    {
        PrintToChat(client, "[AOT] The side can switch only between waves.");
    }
    else if (IsVoteInProgress())
    {
        PrintToChat(client, "[AOT] A vote is already running.");
    }
    else if (delay > 0)
    {
        PrintToChat(client, "[AOT] Wait %d seconds before the next vote.", delay);
    }
    else
    {
        char name[8];
        GetAotSideName(side, name, sizeof(name));
        char info[8];
        IntToString(side, info, sizeof(info));
        Menu vote = new Menu(Menu_AotSideVote, MenuAction_End | MenuAction_VoteEnd | MenuAction_VoteCancel);
        bool attack = side == view_as<int>(TFTeam_Blue) && WantsAotBluAttack();
        vote.SetTitle("All humans switch to %s?\n(you %s; %s)", name, attack ? "attack" : "defend",
            CanAotSwitchLive(side) ? "same wave, credits and upgrades stay" : "the map loads again, mission from wave 1");
        vote.AddItem(info, "Yes");
        vote.AddItem("no", "No");
        vote.ExitButton = false;
        vote.DisplayVoteToAll(AOT_SIDE_VOTE_TIME);
        PrintToChatAll("[AOT] %N asks for all humans to play %s: vote in the menu.", client, name);
        AotTrace("side_vote", "client=%d side=%d", client, side);
    }
}

public int Menu_AotSideVote(Menu menu, MenuAction action, int param1, int param2)
{
    if (action == MenuAction_End)
    {
        delete menu;
    }
    else if (action == MenuAction_VoteCancel)
    {
        PrintToChatAll("[AOT] The side vote ended without a result; the humans keep their side.");
    }
    else if (action == MenuAction_VoteEnd)
    {
        int votes;
        int total;
        GetMenuVoteInfo(param2, votes, total);
        char item[8];
        menu.GetItem(param1, item, sizeof(item));
        float yes = total > 0 ? float(votes) / float(total) : 0.0;
        if (StrEqual(item, "no"))
        {
            yes = 1.0 - yes;
            // The side the vote was for.
            menu.GetItem(0, item, sizeof(item));
        }
        float needed = g_CvarAotTeamVotePercent.FloatValue;
        int side = StringToInt(item);
        if (yes < needed)
        {
            PrintToChatAll("[AOT] The side vote failed: %.0f%% yes, %.0f%% needed.", yes * 100.0, needed * 100.0);
        }
        else if (!IsAotTeamMode() || side == g_AotHumanSide)
        {
            PrintToChatAll("[AOT] The side vote passed, but the humans' side changed meanwhile.");
        }
        else
        {
            PrintToChatAll("[AOT] The side vote passed: %.0f%% yes.", yes * 100.0);
            RequestAotHumanSide(side);
        }
    }
    return 0;
}
