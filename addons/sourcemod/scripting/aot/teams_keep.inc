#if defined _AOT_TEAMS_KEEP_INCLUDED
    #endinput
#endif
#define _AOT_TEAMS_KEEP_INCLUDED

// AOT: keeping the teams right once humans picked them (teams.inc does the
// picking). RED never runs out of humans, the limits hold between waves, a
// mode change sends BLU humans home, and TF2's round start, which moves every
// BLU player to spectator, does not end a human's pick of BLU.
// Included from aot.sp.

// TF2 is starting a round: its move of BLU to spectator keeps the pick.
bool g_AotRoundStarting;

void InitAotTeamsKeep()
{
    HookEvent("player_team", OnAotPlayerTeam, EventHookMode_Pre);
    HookEvent("teamplay_round_start", OnAotTeamsRoundStarting, EventHookMode_Pre);
    HookEvent("teamplay_round_start", OnAotTeamsRoundStart, EventHookMode_PostNoCopy);
    HookEvent("mvm_mission_complete", OnAotTeamsMissionComplete, EventHookMode_PostNoCopy);
}

// On the play modes' tick.
void TickAotTeams()
{
    // Team mode keeps every human on one side, and RED's bots (team_side.inc).
    if (IsAotTeamMode())
    {
        TickAotTeamSide();
        return;
    }
    // Bots left from team mode leave once the mode changed.
    KeepAotDefenderBots();
    if (IsAotWaveRunning())
    {
        KeepAotWaveDefended();
        return;
    }
    KeepAotTeamLimits();
}

// A running wave keeps its teams, but never without a defender: when the
// last human leaves RED (a disconnect, a move to spectator), the latest BLU
// joiner defends at once. With nobody on RED no one fights the robots,
// collects the money or can lose the wave.
void KeepAotWaveDefended()
{
    if (CountAotHumans(view_as<int>(TFTeam_Red)) > 0)
    {
        return;
    }
    int latest = FindAotLatestBluHuman();
    if (latest == -1)
    {
        return;
    }
    AotTrace("red_empty", "client=%d blu=%d", latest, CountAotHumans(view_as<int>(TFTeam_Blue)));
    MoveAotHumanToRed(latest, "RED has no defender left; you defend now.");
}

// Between waves: a lowered aot_blu_humans_max, or RED short of humans (a RED
// player left), sends the last BLU joiners back to RED.
void KeepAotTeamLimits()
{
    int max = AotModeAllowsBluHumans() ? GetAotBluHumansMax() : 0;
    int min = g_CvarAotRedHumansMin.IntValue;
    // Each pass moves one human; a move TF2 refuses must not loop forever.
    for (int pass = 0; pass < MaxClients; pass++)
    {
        int blu = CountAotHumans(view_as<int>(TFTeam_Blue));
        if (blu == 0)
        {
            return;
        }
        char why[128];
        if (blu > max)
        {
            FormatEx(why, sizeof(why), "BLU takes %d human%s now; you are back on RED.", max, max == 1 ? "" : "s");
        }
        else if (CountAotHumans(view_as<int>(TFTeam_Red)) < min)
        {
            FormatEx(why, sizeof(why), "RED needs %d human%s; you are back on RED.", min, min == 1 ? "" : "s");
        }
        else
        {
            return;
        }
        int latest = FindAotLatestBluHuman();
        if (latest == -1)
        {
            return;
        }
        AotTrace("blu_limit", "client=%d blu=%d max=%d min=%d", latest, blu, max, min);
        MoveAotHumanToRed(latest, why);
    }
}

int FindAotLatestBluHuman()
{
    int latest = -1;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotBluHuman(client) && (latest == -1 || g_AotBluSince[client] > g_AotBluSince[latest]))
        {
            latest = client;
        }
    }
    return latest;
}

// Defend mode has no humans on BLU; team mode has all of them on its side.
// The mode changes between waves only.
void OnAotTeamsModeChanged(int newMode)
{
    if (newMode == AOT_MODE_TEAM)
    {
        MoveAotHumansToSide();
        return;
    }
    if (newMode != AOT_MODE_DEFEND)
    {
        return;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        g_AotWantsBlu[client] = false;
        if (IsAotBluHuman(client))
        {
            MoveAotHumanToRed(client, "Humans defend on RED now (aot_mode defend).");
        }
    }
}

// ---- Round starts -----------------------------------------------------------------

// TF2 moves every BLU player to spectator while it handles this event; the
// humans who picked BLU go back one frame later, once the round start is over.
public Action OnAotTeamsRoundStarting(Event event, const char[] name, bool dontBroadcast)
{
    g_AotRoundStarting = true;
    return Plugin_Continue;
}

public void OnAotTeamsRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    g_AotRoundStarting = false;
    RequestFrame(Frame_AotReturnBluHumans);
}

public void Frame_AotReturnBluHumans(any data)
{
    if (!IsAotMvmGame())
    {
        return;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!g_AotWantsBlu[client] || !IsAotHuman(client) || GetClientTeam(client) == view_as<int>(TFTeam_Blue))
        {
            continue;
        }
        if (!AotModeAllowsBluHumans())
        {
            MoveAotHumanToRed(client, IsAotTeamMode() ? "All humans play RED now." : "Humans defend on RED now (aot_mode defend).");
            continue;
        }
        GiveAotRedWallet(client);
        SetAotClientTeam(client, view_as<int>(TFTeam_Blue));
        if (TF2_GetPlayerClass(client) != TFClass_Unknown)
        {
            TF2_RespawnPlayer(client);
        }
        AotTrace("blu_return", "client=%d team=%d currency=%d", client, GetClientTeam(client), GetEntProp(client, Prop_Send, "m_nCurrency"));
    }
    UpdateAotRobotSlots();
}

// Mission complete: RED won, and Mann vs. Machine shows its victory screen
// and then resets the mission (or loads the next one). BLU humans follow
// that flow as the robots' side: they lose the round with the robots and
// stay on BLU, and the round start of the reset brings them back with the
// new mission's money (above).
public void OnAotTeamsMissionComplete(Event event, const char[] name, bool dontBroadcast)
{
    AotTrace("mission_complete", "blu=%d", CountAotHumans(view_as<int>(TFTeam_Blue)));
}

public Action OnAotPlayerTeam(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (client < 1 || client > MaxClients)
    {
        return Plugin_Continue;
    }
    if (g_AotQuietTeamChange[client])
    {
        event.BroadcastDisabled = true;
    }
    if (event.GetInt("oldteam") == view_as<int>(TFTeam_Blue) && IsAotHuman(client))
    {
        // TF2 leaves an invader's buildings standing (blu_rules.inc).
        RemoveAotBuildings(client, false, "team");
        // Any move off BLU but TF2's round start one (TF2 benching an idle
        // player, a command another plugin runs) ends the pick.
        if (!g_AotRoundStarting)
        {
            g_AotWantsBlu[client] = false;
        }
    }
    return Plugin_Continue;
}
