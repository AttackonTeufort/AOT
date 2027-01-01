// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TEAM_SIDE_INCLUDED
    #endinput
#endif
#define _AOT_TEAM_SIDE_INCLUDED

// AOT: team mode (aot_mode team). All humans play one side together, never
// some on RED and some on BLU:
//   - the side is picked when a map loads (aot_team_start: random, red or
//     blu), and a vote or an admin switches it between waves (team_vote.inc);
//   - every team a human asks for (the team menu, "jointeam", autoteam, !blu,
//     !red) means that side; spectator stays open;
//   - with the humans on BLU the mission's robots play RED (robot_team.inc)
//     and no bots are added to fill RED. aot_blu_role picks how: "attack"
//     (the default) keeps the map as it is, the humans attack from BLU's base
//     and the robots defend RED's (blu_attack.inc); "defend" loads the map
//     with its teams swapped (map_swap.inc), the robots attack from the
//     attackers' base and the humans defend as BLU. Only mvm_ maps, made for
//     robots on BLU, keep the humans on RED. A switch between RED and an
//     attacking BLU restarts the round at the same wave (side_live.inc); one
//     to or from a defending BLU loads the map again, from wave 1;
//   - the wave starts once every BLU human is ready (F4), as TF2 starts it
//     only when RED is ready (SyncAotBluReady);
//   - with the humans on BLU nobody on RED can take cash (TF2 gives none to
//     bots, CCurrencyPack::MyTouch), so BLU humans collect it (blu_pickups.inc).
// Included from aot.sp.

// Seconds from the last BLU human's ready to the wave, as TF2 waits for RED.
#define AOT_READY_DELAY 10.0

ConVar g_CvarAotTeamStart;
// The side waiting for the running wave to end; 0 when none.
int g_AotPendingSide;
// The side the next map load gives the humans, set by a side switch
// (map_swap.inc); 0 when aot_team_start decides.
int g_AotNextSide;
// The chat line on the side, once per connection.
bool g_AotSideAnnounced[MAXPLAYERS + 1];

void InitAotTeamSide()
{
    g_CvarAotTeamStart = CreateConVar("aot_team_start", "random", "Team mode: the side the humans play when a map loads: random, red or blu");
    InitAotTeamVote();
    InitAotSideLive();
}

// A new map: the side is the one the map loaded for (map_swap.inc).
void StartAotTeamSide()
{
    g_AotPendingSide = 0;
    StartAotSideLive();
    // A side a switch asked for: the map loaded for it, aot_team_start does
    // not send it back.
    bool chosen = g_AotNextSide != 0;
    g_AotNextSide = 0;
    PickAotHumanSide(chosen);
}

void ForgetAotTeamSideClient(int client)
{
    g_AotSideAnnounced[client] = false;
}

// Set while the map loads too, so a plugin that asks before the configs have
// run does not hear the side of the map before.
void SetAotLoadedSide()
{
    g_AotHumanSide = IsAotLoadedBlu() ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
}

// The humans play the side the map loaded for: BLU on a map loaded for them
// (attacking or reversed), else RED. When the mode or aot_team_start wants the map the other way, it loads
// again.
void PickAotHumanSide(bool chosen)
{
    SetAotLoadedSide();
    LogMessage("AOT: humans play %s%s", IsAotLoadedBlu() ? "BLU" : "RED", g_AotBluAttack ? " and attack" : (g_AotMapSwapped ? " on the reversed map" : ""));
    AotTrace("side", "side=%d swapped=%d attack=%d", g_AotHumanSide, g_AotMapSwapped, g_AotBluAttack);
    if (!IsAotTeamMode())
    {
        if (IsAotLoadedBlu())
        {
            ReloadAotMapForSide(view_as<int>(TFTeam_Red), "not team mode");
        }
        return;
    }
    int start = GetAotStartSide();
    if (start == 0 && IsAotLoadedBlu())
    {
        // A random BLU stays BLU, in the role aot_blu_role asks for.
        start = view_as<int>(TFTeam_Blue);
    }
    if (chosen || start == 0 || !AotSideNeedsReload(start))
    {
        return;
    }
    if (start == view_as<int>(TFTeam_Blue) && !IsAotBotAttributesGuarded())
    {
        LogError("AOT: humans cannot play BLU on this server (the BLU guard did not load); they play RED");
        return;
    }
    ReloadAotMapForSide(start, "aot_team_start");
}

// The mode turned to team (or away from it). Called before teams.inc
// moves anyone.
void OnAotTeamSideModeChanged(int oldMode, int newMode)
{
    g_AotPendingSide = 0;
    if (newMode == AOT_MODE_TEAM && oldMode != AOT_MODE_TEAM)
    {
        for (int client = 1; client <= MaxClients; client++)
        {
            g_AotSideAnnounced[client] = false;
        }
    }
    if (newMode == AOT_MODE_TEAM || IsAotLoadedBlu())
    {
        PickAotHumanSide(false);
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
        AotChat(client, "All humans play %s here.", name);
        OfferAotSideVote(client);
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

// Moves every human on a team to the side; spectators stay. menu: each picks
// a class (teams.inc).
void MoveAotHumansToSide(bool menu = true)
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
            MoveAotHumanToBlu(client, menu);
        }
        else
        {
            MoveAotHumanToRed(client, "", menu);
        }
    }
}

// ---- The tick -------------------------------------------------------------------

// On the play modes' tick, in team mode (teams_keep.inc).
void TickAotTeamSide()
{
    EndAotCashTouch("tick");
    if (g_AotPendingSide != 0 && !IsAotWaveRunning() && (!CanAotSwitchLive(g_AotPendingSide) || IsAotSideSwitchTime()))
    {
        int side = g_AotPendingSide;
        g_AotPendingSide = 0;
        SwitchAotHumanSide(side);
    }
    // A human the side does not hold: another plugin's move, or a join from
    // before team mode.
    MoveAotHumansToSide();
    SyncAotBluReady();
}

// Switches the side now, or at the end of the running wave.
void RequestAotHumanSide(int side)
{
    if (side == g_AotHumanSide)
    {
        g_AotPendingSide = 0;
        CancelAotSideReload();
        return;
    }
    bool live = CanAotSwitchLive(side);
    if (IsAotWaveRunning())
    {
        g_AotPendingSide = side;
        AotChatAll("The humans switch sides when this wave ends.");
        if (live)
        {
            AotChatAll("The mission goes on, with your credits and upgrades.");
        }
        else
        {
            AotChatAll("The map loads again then, and the mission starts from wave 1.");
        }
        return;
    }
    if (live)
    {
        // The tick makes the switch, once the round is ready for a restart.
        g_AotPendingSide = side;
        return;
    }
    SwitchAotHumanSide(side);
}

void SwitchAotHumanSide(int side)
{
    if (side == view_as<int>(TFTeam_Blue) && !IsAotBotAttributesGuarded())
    {
        AotChatAll("Humans cannot play BLU on this server. The server's error log says why.");
        return;
    }
    if (CanAotSwitchLive(side))
    {
        SwitchAotSideLive(side);
        return;
    }
    // The other side needs the map loaded the other way (its teams swapped, or
    // the robots' spawns put in RED's base): it loads again (map_swap.inc).
    if (AotSideNeedsReload(side))
    {
        ReloadAotMapForSide(side, "side switch");
        return;
    }
    if (side == view_as<int>(TFTeam_Blue) && !IsAotLoadedBlu())
    {
        AotChatAll("Humans play RED on this map: it is made for robots on BLU.");
        return;
    }
    g_AotHumanSide = side;
    AotTrace("side_switch", "side=%d", side);
    MoveAotHumansToSide();
    UpdateAotRobotSlots();
}

// ---- Ready ------------------------------------------------------------------

// Between waves, robots on RED: TF2 starts a wave once RED is ready
// (CTFGameRules::PlayerReadyStatus_ShouldStartCountdown), and RED holds no
// human then. Once every BLU human is ready (F4), the wave starts the way a
// ready RED starts it: 10 seconds later.
void SyncAotBluReady()
{
    // Mann vs. Machine waits between waves in TF2's between-rounds state.
    if (!IsAotRobotsRed() || !IsAotMvmGame() || GameRules_GetRoundState() != RoundState_BetweenRounds)
    {
        return;
    }
    int humans;
    int ready;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotBluHuman(client))
        {
            humans++;
            if (GameRules_GetProp("m_bPlayerReady", 1, client) != 0)
            {
                ready++;
            }
        }
    }
    if (humans == 0 || ready < humans)
    {
        return;
    }
    float now = GetGameTime();
    float restart = GameRules_GetPropFloat("m_flRestartRoundTime");
    if (restart < 0.0 || restart > now + AOT_READY_DELAY + 0.1)
    {
        GameRules_SetPropFloat("m_flRestartRoundTime", now + AOT_READY_DELAY, _, true);
        LogMessage("AOT: every BLU human is ready; the wave starts in %.0f seconds", AOT_READY_DELAY);
        AotTrace("blu_ready", "humans=%d", humans);
    }
}

// ---- The chat line --------------------------------------------------------------

void AnnounceAotHumanSide(int client)
{
    if (!IsAotTeamMode() || g_AotSideAnnounced[client] || !IsAotHuman(client) || !IsAotMvmGame())
    {
        return;
    }
    g_AotSideAnnounced[client] = true;
    if (g_AotHumanSide == view_as<int>(TFTeam_Blue) && IsAotBluAttack() && IsAotRobotsOnlyMap())
    {
        AotChat(client, "All humans play BLU: attack! Destroy every robot.");
    }
    else if (g_AotHumanSide == view_as<int>(TFTeam_Blue) && IsAotBluAttack())
    {
        AotChat(client, "All humans play BLU: attack! Complete the objective before the wave's clock runs out.");
    }
    else if (g_AotHumanSide == view_as<int>(TFTeam_Blue))
    {
        AotChat(client, "All humans play BLU: defend BLU's base against RED's robots.");
    }
    else
    {
        AotChat(client, "All humans play RED: defend against the robots.");
    }
    OfferAotSideVote(client);
}
