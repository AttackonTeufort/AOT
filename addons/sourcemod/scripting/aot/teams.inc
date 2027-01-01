// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TEAMS_INCLUDED
    #endinput
#endif
#define _AOT_TEAMS_INCLUDED

// AOT: which team a human plays on, and every move between RED and BLU.
// In team mode every join goes to the humans' side instead (team_side.inc).
// Mann vs. Machine sends a human who asks for BLU to RED
// (CTFGameRules::GetTeamAssignmentOverride). In mixed mode a human may pick
// BLU instead, with the team menu, "jointeam blue" or !blu, as long as BLU
// has room (aot_blu_humans_max) and enough humans stay on RED to fight the
// wave (aot_red_humans_min). RED stays as TF2 made it: its size is
// tf_mvm_defenders_team_size, and RED alone readies up.
// Keeping the teams right afterwards is teams_keep.inc.
// Included from aot.sp.

ConVar g_CvarAotBluHumansMax;
ConVar g_CvarAotRedHumansMin;
ConVar g_CvarAotDefendersSize;

// The human picked BLU. When a round starts (a lost wave, a new mission)
// TF2 moves every BLU player to spectator to clear out the robots
// (CTFGameRules::FireGameEvent, "teamplay_round_start"); this brings the
// humans who picked BLU back.
bool g_AotWantsBlu[MAXPLAYERS + 1];
// When the human joined BLU: the last one in is the first sent back to RED.
float g_AotBluSince[MAXPLAYERS + 1];
// The chat line on how to join BLU, once per connection.
bool g_AotBluHinted[MAXPLAYERS + 1];
// A team change nobody needs to read about in chat (the stop on RED that a
// move to BLU makes for the money, blu_cash.inc).
bool g_AotQuietTeamChange[MAXPLAYERS + 1];

void InitAotTeams()
{
    // 0, the default: no cap of its own, every human but RED's minimum may
    // pick BLU. The robots keep their own count (blu_slots.inc).
    g_CvarAotBluHumansMax = CreateConVar("aot_blu_humans_max", "0", "Most humans on BLU in mixed mode; 0 means no cap, only aot_red_humans_min limits BLU", _, true, 0.0, true, float(MAXPLAYERS));
    // At least one: a wave with nobody on RED has nobody to defend it.
    g_CvarAotRedHumansMin = CreateConVar("aot_red_humans_min", "1", "Humans who stay on RED in mixed mode: BLU takes humans only while RED keeps this many (at least 1)", _, true, 1.0, true, float(MAXPLAYERS));
    g_CvarAotDefendersSize = FindConVar("tf_mvm_defenders_team_size");
    AddCommandListener(OnAotJoinTeamCommand, "jointeam");
    AddCommandListener(OnAotAutoTeamCommand, "autoteam");
    AddCommandListener(OnAotReadyCommand, "tournament_player_readystate");
    RegConsoleCmd("sm_blu", Command_AotBlu, "Join BLU: with the robots in mixed mode, on the humans' side in team mode");
    RegConsoleCmd("sm_red", Command_AotRed, "Join RED and defend");
    InitAotTeamsKeep();
}

// A new map: every human picks again.
void StartAotTeams()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        g_AotWantsBlu[client] = false;
    }
}

void ForgetAotTeamsClient(int client)
{
    g_AotWantsBlu[client] = false;
    g_AotBluHinted[client] = false;
    g_AotQuietTeamChange[client] = false;
}

// ---- Commands ------------------------------------------------------------------

public Action OnAotJoinTeamCommand(int client, const char[] command, int argc)
{
    if (!IsAotHuman(client) || !IsAotMvmGame())
    {
        return Plugin_Continue;
    }
    char team[16];
    GetCmdArg(1, team, sizeof(team));
    if (IsAotTeamMode())
    {
        return JoinAotTeamSide(client, team);
    }
    if (StrEqual(team, "blue", false) || StrEqual(team, "blu", false))
    {
        JoinAotBlu(client);
        return Plugin_Handled;
    }
    if (StrEqual(team, "auto", false))
    {
        return ChooseAotAutoTeam(client);
    }
    if (StrEqual(team, "red", false) && IsAotBluHuman(client))
    {
        JoinAotRed(client);
        return Plugin_Handled;
    }
    // Spectator, or RED from spectator: TF2's own way. Leaving BLU drops the pick.
    g_AotWantsBlu[client] = false;
    return Plugin_Continue;
}

public Action OnAotAutoTeamCommand(int client, const char[] command, int argc)
{
    if (!IsAotHuman(client) || !IsAotMvmGame())
    {
        return Plugin_Continue;
    }
    if (IsAotTeamMode())
    {
        return JoinAotTeamSide(client, "auto");
    }
    return ChooseAotAutoTeam(client);
}

// "Auto" keeps TF2's choice (RED) while RED has room. A BLU human stays on
// BLU, and a human RED has no room for goes to BLU when it may, instead of
// to spectator.
Action ChooseAotAutoTeam(int client)
{
    if (IsAotBluHuman(client))
    {
        return Plugin_Handled;
    }
    if (GetClientTeam(client) == view_as<int>(TFTeam_Red) || HasAotRedRoom(client))
    {
        return Plugin_Continue;
    }
    char reason[16];
    if (CanAotJoinBlu(client, reason, sizeof(reason), false))
    {
        MoveAotHumanToBlu(client);
        return Plugin_Handled;
    }
    return Plugin_Continue;
}

public Action Command_AotBlu(int client, int args)
{
    if (!IsAotHuman(client))
    {
        return Plugin_Handled;
    }
    if (!IsAotMvmGame())
    {
        AotReply(client, "%s works on Mann vs. Machine maps only.", "!blu");
        return Plugin_Handled;
    }
    if (IsAotTeamMode())
    {
        JoinAotTeamSide(client, "blue");
        return Plugin_Handled;
    }
    JoinAotBlu(client);
    return Plugin_Handled;
}

public Action Command_AotRed(int client, int args)
{
    if (!IsAotHuman(client))
    {
        return Plugin_Handled;
    }
    if (IsAotTeamMode() && IsAotMvmGame())
    {
        if (JoinAotTeamSide(client, "red") == Plugin_Continue)
        {
            FakeClientCommandEx(client, "jointeam red");
        }
        return Plugin_Handled;
    }
    if (IsAotBluHuman(client) && IsAotMvmGame())
    {
        JoinAotRed(client);
    }
    else if (GetClientTeam(client) != view_as<int>(TFTeam_Red))
    {
        // TF2's own join, with its RED size check and class menu.
        FakeClientCommandEx(client, "jointeam red");
    }
    return Plugin_Handled;
}

// In mixed mode RED readies up and starts the wave, as in Mann vs. Machine:
// TF2 counts BLU as always ready (CTFGameRules::
// PlayerReadyStatus_ArePlayersOnTeamReady). A BLU human's F4 would do
// nothing, so it gets RED's count instead. In team mode with the humans on
// BLU their own ready starts the wave (team_side.inc's SyncAotBluReady).
public Action OnAotReadyCommand(int client, const char[] command, int argc)
{
    if (!IsAotBluHuman(client) || !IsAotMvmGame() || IsAotTeamMode())
    {
        return Plugin_Continue;
    }
    int red;
    int ready;
    for (int other = 1; other <= MaxClients; other++)
    {
        if (IsAotHuman(other) && GetClientTeam(other) == view_as<int>(TFTeam_Red))
        {
            red++;
            if (GameRules_GetProp("m_bPlayerReady", 1, other) != 0)
            {
                ready++;
            }
        }
    }
    AotChat(client, "RED readies up and starts the wave. Ready on RED: %d of %d", ready, red);
    AotTrace("blu_ready_refused", "client=%d red_ready=%d red=%d", client, ready, red);
    return Plugin_Handled;
}

// ---- Joining ------------------------------------------------------------------

// The most humans BLU takes: aot_blu_humans_max, or every client slot when
// it is 0 (no cap).
int GetAotBluHumansMax()
{
    int max = g_CvarAotBluHumansMax.IntValue;
    return max > 0 ? max : MaxClients;
}

bool JoinAotBlu(int client)
{
    char reason[16];
    if (!CanAotJoinBlu(client, reason, sizeof(reason), true))
    {
        AotTrace("blu_refused", "client=%d reason=%s", client, reason);
        return false;
    }
    MoveAotHumanToBlu(client);
    return true;
}

// reason: one word for the trace. tell: chat says it to the human.
bool CanAotJoinBlu(int client, char[] reason, int maxlen, bool tell)
{
    if (!AotModeAllowsBluHumans())
    {
        strcopy(reason, maxlen, "mode");
        if (tell)
        {
            AotChat(client, "All humans play %s here.", "RED");
        }
        return false;
    }
    // The mode turns to defend when this wave ends: a join now would only
    // be sent back.
    if (g_AotPendingMode == AOT_MODE_DEFEND)
    {
        strcopy(reason, maxlen, "mode_next");
        if (tell)
        {
            AotChat(client, "All humans play RED from the end of this wave.");
        }
        return false;
    }
    if (IsAotBluHuman(client))
    {
        strcopy(reason, maxlen, "on_blu");
        if (tell)
        {
            AotChat(client, "You are on BLU already.");
        }
        return false;
    }
    if (!IsAotBotAttributesGuarded())
    {
        strcopy(reason, maxlen, "guard");
        if (tell)
        {
            AotChat(client, "Humans cannot play BLU on this server. The server's error log says why.");
        }
        return false;
    }
    int max = GetAotBluHumansMax();
    int blu = CountAotHumans(view_as<int>(TFTeam_Blue));
    if (blu >= max)
    {
        strcopy(reason, maxlen, "blu_full");
        if (tell)
        {
            AotChat(client, "BLU is full. Humans on BLU: %d of %d", blu, max);
        }
        return false;
    }
    int min = g_CvarAotRedHumansMin.IntValue;
    int red = CountAotHumans(view_as<int>(TFTeam_Red));
    if (GetClientTeam(client) == view_as<int>(TFTeam_Red))
    {
        red--;
    }
    if (red < min)
    {
        strcopy(reason, maxlen, "red_short");
        if (tell)
        {
            AotChat(client, "BLU opens when RED has more humans. Humans RED must keep: %d", min);
        }
        return false;
    }
    return true;
}

// menu: the human picks a class; a switch of side keeps the class played.
void MoveAotHumanToBlu(int client, bool menu = true)
{
    // A human who comes from spectator has no money yet: a stop on RED gives
    // the same money every RED player has (blu_cash.inc).
    if (GetClientTeam(client) != view_as<int>(TFTeam_Red))
    {
        GiveAotRedWallet(client);
    }
    else
    {
        SyncAotBluCash();
    }
    SetAotClientTeam(client, view_as<int>(TFTeam_Blue));
    g_AotWantsBlu[client] = true;
    g_AotBluSince[client] = GetGameTime();
    if (menu || TF2_GetPlayerClass(client) == TFClass_Unknown)
    {
        ShowVGUIPanel(client, "class_blue");
    }
    UpdateAotRobotSlots();
    AotTrace("blu_join", "client=%d team=%d currency=%d", client, GetClientTeam(client), GetEntProp(client, Prop_Send, "m_nCurrency"));
}

// A BLU human who asks for RED. TF2 sends a human RED has no room for to
// spectator; this one stays on BLU instead.
void JoinAotRed(int client)
{
    if (!HasAotRedRoom(client))
    {
        AotChat(client, "RED is full. Most players on RED: %d", g_CvarAotDefendersSize.IntValue);
        AotTrace("red_refused", "client=%d", client);
        return;
    }
    MoveAotHumanToRed(client, "");
}

// TF2's own move: GetTeamAssignmentOverride gives the human RED's money and
// checks RED's size: one RED has no room for goes to spectator, and is told so.
// why: the text chat says, one without values (texts.inc).
void MoveAotHumanToRed(int client, const char[] why, bool menu = true)
{
    g_AotWantsBlu[client] = false;
    ChangeClientTeam(client, view_as<int>(TFTeam_Red));
    if (GetClientTeam(client) == view_as<int>(TFTeam_Red) && (menu || TF2_GetPlayerClass(client) == TFClass_Unknown))
    {
        ShowVGUIPanel(client, "class_red");
    }
    if (GetClientTeam(client) == view_as<int>(TFTeam_Spectator))
    {
        AotChat(client, "RED is full. Most players on RED: %d", g_CvarAotDefendersSize.IntValue);
    }
    else if (why[0] != '\0')
    {
        AotChat(client, why);
    }
    UpdateAotRobotSlots();
    AotTrace("red_join", "client=%d team=%d currency=%d", client, GetClientTeam(client), GetEntProp(client, Prop_Send, "m_nCurrency"));
}

// RED takes another player: TF2 counts everyone on RED, bots too.
bool HasAotRedRoom(int client)
{
    int red;
    for (int other = 1; other <= MaxClients; other++)
    {
        if (other != client && IsClientInGame(other) && GetClientTeam(other) == view_as<int>(TFTeam_Red))
        {
            red++;
        }
    }
    return red < g_CvarAotDefendersSize.IntValue;
}

// ---- The chat line -------------------------------------------------------------

void HintAotBluJoin(int client)
{
    if (g_AotBluHinted[client] || !IsAotHuman(client) || !IsAotMvmGame() || g_AotMode != AOT_MODE_MIXED)
    {
        return;
    }
    g_AotBluHinted[client] = true;
    AotChat(client, "Attack with the robots: type !blu to join BLU, !red to defend again.");
    if (g_CvarAotBluHumansMax.IntValue > 0)
    {
        AotChat(client, "Most humans on BLU: %d", g_CvarAotBluHumansMax.IntValue);
    }
    AotTrace("blu_hint", "client=%d", client);
}
