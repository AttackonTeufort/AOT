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
//   - with the humans on BLU, RED is defended by TF2's own bots (tf_bot_add,
//     aot_team_red_bots of them). They are ready for the wave once every BLU
//     human is ready (F4), as TF2 starts a wave only when all of RED is ready
//     (CTFGameRules::PlayerReadyStatus_ArePlayersOnTeamReady);
//   - with the humans on BLU nobody on RED can take cash (TF2 gives none to
//     bots, CCurrencyPack::MyTouch), so BLU humans collect it (blu_pickups.inc).
// Included from aot.sp.

// Defender bots carry this name and a number: a bot with it is AOT's, not
// one of the mission's robots.
#define AOT_DEFENDER_NAME "Defender Bot"

ConVar g_CvarAotTeamStart;
ConVar g_CvarAotTeamRedBots;
ConVar g_CvarAotTeamBotSkill;
// The side waiting for the running wave to end; 0 when none.
int g_AotPendingSide;
// The chat line on the side, once per connection.
bool g_AotSideAnnounced[MAXPLAYERS + 1];

void InitAotTeamSide()
{
    g_CvarAotTeamStart = CreateConVar("aot_team_start", "random", "Team mode: the side the humans play when a map loads: random, red or blu");
    g_CvarAotTeamRedBots = CreateConVar("aot_team_red_bots", "6", "Team mode: TF2 bots that defend RED while the humans play BLU (at most tf_mvm_defenders_team_size)", _, true, 0.0, true, float(MAXPLAYERS));
    g_CvarAotTeamBotSkill = CreateConVar("aot_team_red_bot_skill", "hard", "Team mode: how well RED's bots play: easy, normal, hard or expert");
    InitAotTeamVote();
}

// A new map: pick the side.
void StartAotTeamSide()
{
    g_AotPendingSide = 0;
    PickAotHumanSide();
    // Bots left from the last map leave if this map plays no Mann vs.
    // Machine; the play modes' tick, which keeps them, runs on such maps only.
    CreateTimer(5.0, Timer_AotCheckDefenderMap, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_AotCheckDefenderMap(Handle timer)
{
    if (!IsAotMvmGame())
    {
        KickAotDefenderBots(0);
    }
    return Plugin_Stop;
}

void ForgetAotTeamSideClient(int client)
{
    g_AotSideAnnounced[client] = false;
}

void PickAotHumanSide()
{
    char start[16];
    g_CvarAotTeamStart.GetString(start, sizeof(start));
    int side;
    if (StrEqual(start, "red", false))
    {
        side = view_as<int>(TFTeam_Red);
    }
    else if (StrEqual(start, "blu", false) || StrEqual(start, "blue", false))
    {
        side = view_as<int>(TFTeam_Blue);
    }
    else
    {
        if (!StrEqual(start, "random", false))
        {
            LogError("AOT: aot_team_start \"%s\" is not random, red or blu; picking at random", start);
        }
        side = GetRandomInt(0, 1) == 0 ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
    }
    if (side == view_as<int>(TFTeam_Blue) && !IsAotBotAttributesGuarded())
    {
        LogError("AOT: humans cannot play BLU on this server (the BLU guard did not load); they play RED");
        side = view_as<int>(TFTeam_Red);
    }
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
    KeepAotDefenderBots();
    SyncAotDefenderReady();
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
    if (side == view_as<int>(TFTeam_Blue) && !IsAotBotAttributesGuarded())
    {
        PrintToChatAll("[AOT] Humans cannot play BLU on this server (see the server's error log).");
        return;
    }
    g_AotHumanSide = side;
    char name[8];
    GetAotSideName(side, name, sizeof(name));
    LogMessage("AOT: humans play %s", name);
    AotTrace("side_switch", "side=%d", side);
    if (side == view_as<int>(TFTeam_Red))
    {
        // RED makes room: its bots leave before the humans come.
        KickAotDefenderBots(0);
        PrintToChatAll("[AOT] All humans play RED now: defend against the robots.");
    }
    else
    {
        PrintToChatAll("[AOT] All humans play BLU now: attack with the robots. TF2's bots defend RED.");
    }
    MoveAotHumansToSide();
    KeepAotDefenderBots();
}

// ---- RED's bots -----------------------------------------------------------------

bool IsAotDefenderBot(int client)
{
    if (!IsClientConnected(client) || !IsFakeClient(client) || g_AotTestHuman[client] || IsClientSourceTV(client) || IsClientReplay(client))
    {
        return false;
    }
    char name[MAX_NAME_LENGTH];
    return GetClientName(client, name, sizeof(name)) && StrContains(name, AOT_DEFENDER_NAME) == 0;
}

// How many bots RED needs now.
int GetAotDefendersWanted()
{
    if (!IsAotTeamMode() || g_AotHumanSide != view_as<int>(TFTeam_Blue) || CountAotHumans(view_as<int>(TFTeam_Blue)) == 0)
    {
        return 0;
    }
    int wanted = g_CvarAotTeamRedBots.IntValue;
    int size = g_CvarAotDefendersSize.IntValue;
    return wanted < size ? wanted : size;
}

// One bot joins per tick; extra bots leave between waves (a running wave
// keeps its defenders).
void KeepAotDefenderBots()
{
    int wanted = GetAotDefendersWanted();
    int count;
    bool used[MAXPLAYERS + 1];
    char name[MAX_NAME_LENGTH];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotDefenderBot(client))
        {
            count++;
            GetClientName(client, name, sizeof(name));
            int number = StringToInt(name[strlen(AOT_DEFENDER_NAME)]);
            if (number > 0 && number <= MAXPLAYERS)
            {
                used[number] = true;
            }
        }
    }
    // A full server keeps one client slot open for a human who joins: Mann
    // vs. Machine already holds tf_mvm_max_invaders slots for its robots
    // (CPopulationManager::AllocateBots).
    int free = MaxClients - GetClientCount(false);
    if (count > 0 && free == 0 && !IsAotWaveRunning())
    {
        wanted = count - 1;
    }
    if (count > wanted && !IsAotWaveRunning())
    {
        KickAotDefenderBots(wanted);
    }
    else if (count < wanted && free >= 2)
    {
        int number = 1;
        while (number < MAXPLAYERS && used[number])
        {
            number++;
        }
        char skill[16];
        GetAotDefenderSkill(skill, sizeof(skill));
        ServerCommand("tf_bot_add 1 red %s noquota \"%s %d\"", skill, AOT_DEFENDER_NAME, number);
        AotTrace("defender_add", "number=%d count=%d wanted=%d skill=%s", number, count, wanted, skill);
    }
}

void GetAotDefenderSkill(char[] skill, int maxlen)
{
    g_CvarAotTeamBotSkill.GetString(skill, maxlen);
    if (!StrEqual(skill, "easy", false) && !StrEqual(skill, "normal", false) && !StrEqual(skill, "hard", false) && !StrEqual(skill, "expert", false))
    {
        LogError("AOT: aot_team_red_bot_skill \"%s\" is not easy, normal, hard or expert; using hard", skill);
        g_CvarAotTeamBotSkill.SetString("hard");
        strcopy(skill, maxlen, "hard");
    }
}

// Kicks defender bots until `keep` are left, the last ones first.
void KickAotDefenderBots(int keep)
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotDefenderBot(client))
        {
            count++;
        }
    }
    for (int client = MaxClients; client >= 1 && count > keep; client--)
    {
        if (IsAotDefenderBot(client))
        {
            AotTrace("defender_kick", "client=%d count=%d keep=%d", client, count, keep);
            KickClient(client, "RED needs no more bots");
            count--;
        }
    }
}

// Between waves: RED's bots are ready once every BLU human is, so F4 on BLU
// starts the wave as it does on RED.
void SyncAotDefenderReady()
{
    if (IsAotWaveRunning() || g_AotHumanSide != view_as<int>(TFTeam_Blue))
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
    int want = humans > 0 && ready == humans ? 1 : 0;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotDefenderBot(client) && IsClientInGame(client) && GameRules_GetProp("m_bPlayerReady", 1, client) != want)
        {
            GameRules_SetProp("m_bPlayerReady", want, 1, client);
            AotTrace("defender_ready", "client=%d ready=%d", client, want);
        }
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
    if (g_AotHumanSide == view_as<int>(TFTeam_Blue))
    {
        PrintToChat(client, "[AOT] All humans play BLU this map: attack with the robots. TF2's bots defend RED. Type !side to vote for RED.");
    }
    else
    {
        PrintToChat(client, "[AOT] All humans play RED this map: defend against the robots. Type !side to vote for BLU.");
    }
}
