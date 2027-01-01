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

//
// A vote is shown to the humans on RED and BLU, and passes when the yes votes
// reach aot_team_vote_percent of the humans on RED and BLU when it ends, two
// at least with three humans or more
// (team_vote_math.inc). Only a player on a team starts one, and then waits
// aot_team_vote_cooldown seconds before its next, or
// aot_team_vote_fail_cooldown after a vote that failed.

#include "team_vote_math.inc"

#define AOT_SIDE_VOTE_TIME 20

ConVar g_CvarAotTeamVote;
ConVar g_CvarAotTeamVotePercent;
ConVar g_CvarAotTeamVoteCooldown;
ConVar g_CvarAotTeamVoteFailCooldown;
// Each player's last side vote: {started at (GetEngineTime), failed}.
StringMap g_AotSideVoteLast;
// The vote running now: who started it and the humans it was shown to.
char g_AotSideVoteBy[24];
int g_AotSideVoteHumans;

void InitAotTeamVote()
{
    g_CvarAotTeamVote = CreateConVar("aot_team_vote", "1", "Team mode: players may vote to switch the humans' side between waves (!side); admins always switch at once", _, true, 0.0, true, 1.0);
    g_CvarAotTeamVotePercent = CreateConVar("aot_team_vote_percent", "0.6", "Share of the humans on RED and BLU who must vote yes for a side vote to pass (two at least with three humans or more)", _, true, AOT_SIDE_VOTE_LEAST_SHARE, true, 1.0);
    g_CvarAotTeamVoteCooldown = CreateConVar("aot_team_vote_cooldown", "120", "Seconds a player waits after starting a side vote before it may start another", _, true, 0.0);
    g_CvarAotTeamVoteFailCooldown = CreateConVar("aot_team_vote_fail_cooldown", "300", "Seconds a player waits after a side vote it started failed", _, true, 0.0);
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
    else if (side == g_AotHumanSide && (g_AotPendingSide != 0 || g_AotSideReload != null))
    {
        // The side they play already: takes back a switch that still waits,
        // for the wave's end or for the map to load again.
        RequestAotHumanSide(side);
        AotDevPrint(client, "Humans stay on %s: the side switch is cancelled", name);
        AotChatAll("The side switch is cancelled.");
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
    if (!IsAotMvmGame())
    {
        AotReply(client, "%s works on Mann vs. Machine maps only.", "!side");
        return Plugin_Handled;
    }
    if (!IsAotTeamMode())
    {
        AotReply(client, "!side works only where all humans play one side.");
        return Plugin_Handled;
    }
    int side = GetAotOtherSide(g_AotHumanSide);
    char name[8];
    GetAotSideName(side, name, sizeof(name));
    if (side == view_as<int>(TFTeam_Blue) && !IsAotMapSwappable())
    {
        AotChat(client, "Humans play RED on this map: it is made for robots on BLU.");
    }
    else if (g_AotPendingSide == side)
    {
        AotChat(client, "The humans switch to %s when this wave ends.", name);
    }
    else if (CheckCommandAccess(client, "sm_aot_side", ADMFLAG_CHANGEMAP))
    {
        char admin[AOT_SHOWN_NAME];
        GetAotShownName(client, admin, sizeof(admin));
        AotChatAll("%s switched the humans to %s.", admin, name);
        RequestAotHumanSide(side);
    }
    else
    {
        StartAotSideVote(client, side);
    }
    return Plugin_Handled;
}

// Humans on RED or BLU: the players a side vote is for. clients gets them.
int CollectAotSideVoters(int[] clients, int size)
{
    int count;
    for (int client = 1; client <= MaxClients && count < size; client++)
    {
        if (IsClientInGame(client) && !IsFakeClient(client) && IsAotSideVoteTeam(client))
        {
            clients[count++] = client;
        }
    }
    return count;
}

bool IsAotSideVoteTeam(int client)
{
    TFTeam team = TF2_GetClientTeam(client);
    return team == TFTeam_Red || team == TFTeam_Blue;
}

// The key a player's waits are kept under: its Steam account, so leaving and
// joining again does not start them over.
void GetAotSideVoteKey(int client, char[] key, int size)
{
    int account = GetSteamAccountID(client);
    if (account > 0)
    {
        FormatEx(key, size, "a%d", account);
    }
    else
    {
        FormatEx(key, size, "u%d", GetClientUserId(client));
    }
}

// Seconds before this player may start another side vote.
float GetAotSideVoteWaitFor(int client)
{
    char key[24];
    GetAotSideVoteKey(client, key, sizeof(key));
    any last[2];
    if (g_AotSideVoteLast == null || !g_AotSideVoteLast.GetArray(key, last, sizeof(last)))
    {
        return 0.0;
    }
    return GetAotSideVoteWait(GetEngineTime(), view_as<float>(last[0]), view_as<bool>(last[1]), g_CvarAotTeamVoteCooldown.FloatValue, g_CvarAotTeamVoteFailCooldown.FloatValue);
}

void NoteAotSideVote(const char[] key, bool failed)
{
    if (g_AotSideVoteLast == null)
    {
        g_AotSideVoteLast = new StringMap();
    }
    any last[2];
    if (!failed || !g_AotSideVoteLast.GetArray(key, last, sizeof(last)))
    {
        last[0] = GetEngineTime();
    }
    last[1] = failed;
    g_AotSideVoteLast.SetArray(key, last, sizeof(last));
}

// Only where !side is not refused: not on an mvm_ map, nor with votes off.
void OfferAotSideVote(int client)
{
    if (!IsAotMapSwappable() || !g_CvarAotTeamVote.BoolValue)
    {
        return;
    }
    char other[8];
    GetAotSideName(GetAotOtherSide(g_AotHumanSide), other, sizeof(other));
    AotChat(client, "Type !side to vote for all humans to play %s.", other);
}

void StartAotSideVote(int client, int side)
{
    int delay = CheckVoteDelay();
    float wait = GetAotSideVoteWaitFor(client);
    if (!g_CvarAotTeamVote.BoolValue)
    {
        AotChat(client, "Side votes are off on this server.");
    }
    else if (!IsAotSideVoteTeam(client))
    {
        AotChat(client, "Join RED or BLU to start a side vote.");
    }
    else if (IsAotWaveRunning())
    {
        AotChat(client, "The side can switch only between waves.");
    }
    else if (IsVoteInProgress())
    {
        AotChat(client, "A vote is already running.");
    }
    else if (delay > 0)
    {
        AotChat(client, "The next vote is possible in %d s.", delay);
    }
    else if (wait > 0.0)
    {
        AotChat(client, "You can start another side vote in %d s.", RoundToCeil(wait));
    }
    else
    {
        int[] voters = new int[MaxClients];
        int humans = CollectAotSideVoters(voters, MaxClients);
        char name[8];
        GetAotSideName(side, name, sizeof(name));
        char info[8];
        IntToString(side, info, sizeof(info));
        Menu vote = new Menu(Menu_AotSideVote, MenuAction_End | MenuAction_VoteCancel | MenuAction_Display | MenuAction_DisplayItem);
        vote.VoteResultCallback = Menu_AotSideVoteResult;
        vote.SetTitle("%s", name);
        vote.AddItem(info, "Yes");
        vote.AddItem("no", "No");
        vote.ExitButton = false;
        if (!vote.DisplayVote(voters, humans, AOT_SIDE_VOTE_TIME))
        {
            AotChat(client, "The side vote could not start; try again in a moment.");
            return;
        }
        g_AotSideVoteHumans = humans;
        GetAotSideVoteKey(client, g_AotSideVoteBy, sizeof(g_AotSideVoteBy));
        NoteAotSideVote(g_AotSideVoteBy, false);
        int needed = GetAotSideVotesNeeded(humans, g_CvarAotTeamVotePercent.FloatValue);
        char asker[AOT_SHOWN_NAME];
        GetAotShownName(client, asker, sizeof(asker));
        AotChatAll("%s asks for all humans to play %s: vote in the menu.", asker, name);
        AotChatAll("Yes votes needed: %d of %d", needed, humans);
        LogMessage("AOT: %L started a side vote for %s on %s: %d yes of %d humans needed", client, name, g_AotMap, needed, humans);
        AotTrace("side_vote", "client=%d side=%d humans=%d needed=%d", client, side, humans, needed);
    }
}

// What the switch means, one fact a line with an empty line between them.
void ShowAotSideVoteTitle(Menu menu, int client, any panel)
{
    char item[8];
    menu.GetItem(0, item, sizeof(item));
    int side = StringToInt(item);
    char name[8];
    GetAotSideName(side, name, sizeof(name));
    char ask[128];
    char job[96];
    char cost[160];
    AotText(client, ask, sizeof(ask), "All humans switch to %s?", name);
    if (side == view_as<int>(TFTeam_Blue) && WantsAotBluAttack())
    {
        AotText(client, job, sizeof(job), "You attack.");
    }
    else
    {
        AotText(client, job, sizeof(job), "You defend.");
    }
    if (CanAotSwitchLive(side))
    {
        AotText(client, cost, sizeof(cost), "The wave, your credits and your upgrades stay.");
    }
    else
    {
        AotText(client, cost, sizeof(cost), "The map loads again, and the mission starts from wave 1.");
    }
    char title[400];
    FormatEx(title, sizeof(title), "%s%s%s%s%s\n ", ask, AOT_GAP, job, AOT_GAP, cost);
    SetAotVoteTitle(panel, title);
}

public int Menu_AotSideVote(Menu menu, MenuAction action, int param1, int param2)
{
    if (action == MenuAction_End)
    {
        delete menu;
    }
    else if (action == MenuAction_Display)
    {
        ShowAotSideVoteTitle(menu, param1, param2);
    }
    else if (action == MenuAction_DisplayItem)
    {
        return DrawAotYesNo(param1, param2);
    }
    else if (action == MenuAction_VoteCancel)
    {
        // Nobody voted: as good as a no. An admin's cancel is none.
        if (param1 == VoteCancel_NoVotes)
        {
            NoteAotSideVote(g_AotSideVoteBy, true);
        }
        AotChatAll("The side vote ended without a result; the humans keep their side.");
        LogMessage("AOT: the side vote on %s ended without a result", g_AotMap);
    }
    return 0;
}

// The yes votes count against the humans on RED and BLU when the vote ends,
// not against the votes cast nor the humans at its start: a human who left
// or went to spectate meanwhile is not there to agree, and one who joined a
// team counts as a no (team_vote_math.inc). Only the votes of humans still on
// a team count as yes.
public void Menu_AotSideVoteResult(Menu menu, int num_votes, int num_clients, const int[][] client_info, int num_items, const int[][] item_info)
{
    int yes;
    for (int i = 0; i < num_clients; i++)
    {
        int voter = client_info[i][VOTEINFO_CLIENT_INDEX];
        if (client_info[i][VOTEINFO_CLIENT_ITEM] == 0 && voter > 0 && voter <= MaxClients && IsClientInGame(voter)
            && !IsFakeClient(voter) && IsAotSideVoteTeam(voter))
        {
            yes++;
        }
    }
    int[] present = new int[MaxClients];
    int humans = CollectAotSideVoters(present, MaxClients);
    char item[8];
    menu.GetItem(0, item, sizeof(item));
    int side = StringToInt(item);
    char name[8];
    GetAotSideName(side, name, sizeof(name));
    float share = g_CvarAotTeamVotePercent.FloatValue;
    int needed = GetAotSideVotesNeeded(humans, share);
    bool passed = HasAotSideVotePassed(yes, humans, share);
    LogMessage("AOT: the side vote for %s on %s %s: %d yes of %d humans on a team now (%d at the start), %d needed, %d votes cast", name, g_AotMap,
        passed ? "passed" : "failed", yes, humans, g_AotSideVoteHumans, needed, num_votes);
    if (!passed)
    {
        NoteAotSideVote(g_AotSideVoteBy, true);
        AotChatAll("The side vote failed: %d yes of %d players, %d needed.", yes, humans, needed);
    }
    else if (!IsAotTeamMode() || side == g_AotHumanSide)
    {
        AotChatAll("The side vote passed, but the humans' side changed meanwhile.");
    }
    else
    {
        AotChatAll("The side vote passed: %d yes of %d players.", yes, humans);
        RequestAotHumanSide(side);
    }
}
