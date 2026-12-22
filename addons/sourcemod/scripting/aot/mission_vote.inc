// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MISSION_VOTE_INCLUDED
    #endinput
#endif
#define _AOT_MISSION_VOTE_INCLUDED

// AOT: the mission commands, the players' mission menu and its vote.
// Included from aot.sp.
//
//   sm_aot_missions [filter]   anyone: the missions this map can run, in the console
//   sm_aot_mission <name>      admin (change-map flag): switch this map to a mission now
//   sm_mission, sm_missions [name]   players (!mission, !missions): a menu by tier, then by mission
//
// An admin's pick in the menu switches at once. Anyone else's starts
// SourceMod's yes/no vote (aot_mission_vote), between waves only: a new
// mission starts again at wave 1, so it must not cut a wave short. A vote
// that passes while a wave started meanwhile switches when that wave ends.
// Every switch goes through LoadAotMission (missions.inc).

#define AOT_MISSION_VOTE_TIME 20

ConVar g_CvarAotMissionVote;
ConVar g_CvarAotMissionVotePercent;
char g_AotVoteMission[AOT_MAX_MISSION];
char g_AotVoteMap[PLATFORM_MAX_PATH];
// A passed vote waits for the running wave to end; GetGameTime() starts over
// on every map, so an old one is not taken for this map's.
bool g_AotVotePending;
float g_AotVotePassedAt;

void InitAotMissionCommands()
{
    g_CvarAotMissionVote = CreateConVar("aot_mission_vote", "1", "Players may vote to switch the AOT mission between waves (!mission, !missions); admins always switch at once", _, true, 0.0, true, 1.0);
    g_CvarAotMissionVotePercent = CreateConVar("aot_mission_vote_percent", "0.6", "Share of yes votes, of those who voted, a mission vote needs to pass", _, true, 0.0, true, 1.0);
    RegConsoleCmd("sm_aot_missions", Command_AotMissions, "sm_aot_missions [filter]: the missions this map can run");
    RegAdminCmd("sm_aot_mission", Command_AotMission, ADMFLAG_CHANGEMAP, "sm_aot_mission <name>: switch this AOT map to a mission now");
    RegConsoleCmd("sm_mission", Command_Mission, "sm_mission [name]: pick this map's next mission from a menu (a vote, between waves)");
    RegConsoleCmd("sm_missions", Command_Mission, "sm_missions [name]: the same as sm_mission");
    HookEvent("mvm_wave_complete", OnAotMissionWaveEnd, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", OnAotMissionWaveEnd, EventHookMode_PostNoCopy);
    InitAotPopfileCheck();
    InitAotGateBots();
}

// ---- sm_aot_missions, sm_aot_mission -----------------------------------------------

public Action Command_AotMissions(int client, int args)
{
    char filter[64];
    GetCmdArgString(filter, sizeof(filter));
    StripQuotes(filter);
    TrimString(filter);
    ArrayList entries = GetAotMenuMissions();
    ArrayList lines = new ArrayList(ByteCountToCells(256));
    AotCatalogEntry entry;
    char line[256];
    char label[AOT_MISSION_LABEL];
    char loadName[AOT_MAX_MISSION];
    int shown;
    for (int index = 0; index < entries.Length; index++)
    {
        entries.GetArray(index, entry);
        FormatAotEntryLabel(entry, label, sizeof(label));
        if (filter[0] != '\0' && StrContains(entry.name, filter, false) == -1 && StrContains(label, filter, false) == -1 && !StrEqual(entry.tier, filter, false) && !StrEqual(entry.source, filter, false))
        {
            continue;
        }
        if (entry.tier[0] == '\0')
        {
            strcopy(entry.tier, sizeof(entry.tier), "-");
        }
        FormatEx(line, sizeof(line), "%s: %s [%s", entry.name, label, entry.tier);
        if (entry.waves > 0)
        {
            // Off payload maps each Tank is a giant (mission_tanks.inc).
            Format(line, sizeof(line), "%s, %d waves, %d robots, %d tanks", line, entry.waves, entry.robots, IsAotTankMap() ? entry.tanks : 0);
        }
        Format(line, sizeof(line), "%s%s]", line, StrEqual(entry.source, "tf2") ? ", TF2's own" : "");
        if (entry.listed)
        {
            // The map file's own missions, as a map maker checks them.
            AOT_GetPopfileLoadName(g_AotMap, entry.name, loadName, sizeof(loadName));
            Format(line, sizeof(line), "%s, map file (%s.pop)%s", line, loadName, AOT_ArePopfileBasesPresent(loadName) ? "" : ", INCOMPLETE: see the error log");
        }
        if (g_AotRuntime && IsAotRunningMission(entry.name))
        {
            StrCat(line, sizeof(line), ", running");
        }
        lines.PushString(line);
        shown++;
    }
    if (filter[0] != '\0')
    {
        FormatEx(line, sizeof(line), "%d of the %d missions %s can run match \"%s\"", shown, entries.Length, g_AotMap, filter);
    }
    else
    {
        FormatEx(line, sizeof(line), "%s can run %d missions: sm_aot_mission <name> (admins) or !mission", g_AotMap, entries.Length);
    }
    lines.PushString(line);
    if (!g_AotPlanned)
    {
        FormatEx(line, sizeof(line), "%s did not load as AOT, so it runs none of them now", g_AotMap);
        lines.PushString(line);
    }
    delete entries;
    PrintAotLines(client, lines);
    return AotDevDone(client);
}

public Action Command_AotMission(int client, int args)
{
    char mission[AOT_MAX_MISSION];
    GetCmdArg(1, mission, sizeof(mission));
    TrimString(mission);
    if (args < 1 || mission[0] == '\0')
    {
        AotDevPrint(client, "Usage: sm_aot_mission <name>. sm_aot_missions lists this map's missions");
    }
    else if (!g_AotPlanned)
    {
        AotDevPrint(client, "%s did not load as AOT, so it cannot switch missions", g_AotMap);
    }
    else if (LoadAotMission(mission))
    {
        AotDevPrint(client, "%s now runs mission %s", g_AotMap, mission);
        CancelAotMissionVote();
    }
    else
    {
        AotDevPrint(client, "%s stays on mission %s: %s is not a safe name or its files are incomplete (see the error log)", g_AotMap, g_AotPopfile, mission);
    }
    return AotDevDone(client);
}

// ---- sm_mission: the menu ----------------------------------------------------------

public Action Command_Mission(int client, int args)
{
    if (client == 0)
    {
        ReplyToCommand(client, "[AOT] sm_mission is a menu for players; the server uses sm_aot_missions and sm_aot_mission");
    }
    else if (!g_AotPlanned)
    {
        ReplyToCommand(client, "[AOT] This map does not run AOT missions.");
    }
    else if (args > 0)
    {
        char mission[AOT_MAX_MISSION];
        GetCmdArg(1, mission, sizeof(mission));
        TrimString(mission);
        ChooseAotMission(client, mission);
    }
    else
    {
        ShowAotTierMenu(client);
    }
    return Plugin_Handled;
}

// Chat says so when a menu cannot open; without it a player only sees nothing
// happen.
// SourceMod shows bots no menu, so for one, which only the host check sends
// here, the server console says what it would have seen.
void OpenAotMissionMenu(Menu menu, int client)
{
    if (IsFakeClient(client))
    {
        PrintToServer("[AOT] mission menu for a bot: %d choices", menu.ItemCount);
        delete menu;
        return;
    }
    if (!menu.Display(client, MENU_TIME_FOREVER) && IsClientInGame(client))
    {
        PrintToChat(client, "[AOT] The mission menu could not open now. Close any other menu and type !mission again.");
    }
}

void ShowAotTierMenu(int client)
{
    OpenAotMissionMenu(BuildAotTierMenu(), client);
}

// The menu of the tiers this map has missions of.
Menu BuildAotTierMenu()
{
    int counts[sizeof(g_AotTierNames)];
    ArrayList entries = GetAotMenuMissions();
    AotCatalogEntry entry;
    for (int index = 0; index < entries.Length; index++)
    {
        entries.GetArray(index, entry);
        counts[GetAotTierRank(entry.tier)]++;
    }
    char running[AOT_MISSION_LABEL];
    GetAotMissionLabel(g_AotPopfile, running, sizeof(running));
    Menu menu = new Menu(Menu_AotTiers);
    menu.SetTitle("Missions on %s\nRunning: %s", g_AotMap, running);
    char info[8];
    char text[64];
    char tier[32];
    for (int rank = 0; rank < sizeof(counts); rank++)
    {
        if (counts[rank] > 0)
        {
            IntToString(rank, info, sizeof(info));
            GetAotTierName(rank, tier, sizeof(tier));
            FormatEx(text, sizeof(text), "%s (%d)", tier, counts[rank]);
            menu.AddItem(info, text);
        }
    }
    if (entries.Length == 0)
    {
        menu.AddItem("", "This map has no mission to switch to", ITEMDRAW_DISABLED);
    }
    delete entries;
    return menu;
}

public int Menu_AotTiers(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
    }
    else if (action == MenuAction_Select)
    {
        char info[8];
        menu.GetItem(item, info, sizeof(info));
        ShowAotTierMissions(client, StringToInt(info));
    }
    return 0;
}

void ShowAotTierMissions(int client, int rank)
{
    OpenAotMissionMenu(BuildAotTierMissions(rank), client);
}

// The menu of one tier's missions; the running one cannot be picked.
Menu BuildAotTierMissions(int rank)
{
    char tier[32];
    GetAotTierName(rank, tier, sizeof(tier));
    Menu menu = new Menu(Menu_AotMissions);
    menu.SetTitle("%s missions on %s", tier, g_AotMap);
    menu.ExitBackButton = true;
    ArrayList entries = GetAotMenuMissions();
    AotCatalogEntry entry;
    char label[AOT_MISSION_LABEL];
    char text[128];
    for (int index = 0; index < entries.Length; index++)
    {
        entries.GetArray(index, entry);
        if (GetAotTierRank(entry.tier) != rank)
        {
            continue;
        }
        FormatAotEntryLabel(entry, label, sizeof(label));
        bool running = IsAotRunningMission(entry.name);
        if (entry.waves > 0)
        {
            FormatEx(text, sizeof(text), "%s (%d waves)%s", label, entry.waves, running ? ", running" : "");
        }
        else
        {
            FormatEx(text, sizeof(text), "%s%s", label, running ? ", running" : "");
        }
        menu.AddItem(entry.name, text, running ? ITEMDRAW_DISABLED : ITEMDRAW_DEFAULT);
    }
    delete entries;
    return menu;
}

public int Menu_AotMissions(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
    }
    else if (action == MenuAction_Cancel && item == MenuCancel_ExitBack)
    {
        ShowAotTierMenu(client);
    }
    else if (action == MenuAction_Select)
    {
        char mission[AOT_MAX_MISSION];
        menu.GetItem(item, mission, sizeof(mission));
        ChooseAotMission(client, mission);
    }
    return 0;
}

// A player picked a mission: an admin switches to it, anyone else asks for
// a vote.
void ChooseAotMission(int client, const char[] mission)
{
    char label[AOT_MISSION_LABEL];
    GetAotMissionLabel(mission, label, sizeof(label));
    if (!g_AotPlanned)
    {
        PrintToChat(client, "[AOT] This map does not run AOT missions.");
    }
    else if (IsAotRunningMission(mission))
    {
        PrintToChat(client, "[AOT] %s is already running.", label);
    }
    else if (!IsAotMissionOnMap(mission, g_AotMap))
    {
        PrintToChat(client, "[AOT] %s is not a mission %s can run. sm_aot_missions lists them.", mission, g_AotMap);
    }
    else if (CheckCommandAccess(client, "sm_aot_mission", ADMFLAG_CHANGEMAP))
    {
        SwitchAotMission(client, mission);
    }
    else
    {
        StartAotMissionVote(client, mission);
    }
}

// Switches now; client 0 for a passed vote.
bool SwitchAotMission(int client, const char[] mission)
{
    char label[AOT_MISSION_LABEL];
    GetAotMissionLabel(mission, label, sizeof(label));
    if (!LoadAotMission(mission))
    {
        PrintToChatAll("[AOT] %s could not be loaded; the mission stays. The server's error log says why.", label);
        return false;
    }
    CancelAotMissionVote();
    if (client != 0 && IsClientInGame(client))
    {
        PrintToChatAll("[AOT] %N switched the mission to %s.", client, label);
    }
    else
    {
        PrintToChatAll("[AOT] The mission is now %s.", label);
    }
    return true;
}

// ---- the vote ----------------------------------------------------------------------

void StartAotMissionVote(int client, const char[] mission)
{
    int delay = CheckVoteDelay();
    if (!g_CvarAotMissionVote.BoolValue)
    {
        PrintToChat(client, "[AOT] Mission votes are off on this server.");
    }
    else if (IsAotWaveRunning())
    {
        PrintToChat(client, "[AOT] The mission can change only between waves.");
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
        char label[AOT_MISSION_LABEL];
        GetAotMissionLabel(mission, label, sizeof(label));
        Menu vote = new Menu(Menu_AotMissionVote, MenuAction_End | MenuAction_VoteEnd | MenuAction_VoteCancel);
        vote.SetTitle("Switch the mission to %s?\n(it starts at wave 1)", label);
        vote.AddItem("yes", "Yes");
        vote.AddItem("no", "No");
        vote.ExitButton = false;
        strcopy(g_AotVoteMission, sizeof(g_AotVoteMission), mission);
        strcopy(g_AotVoteMap, sizeof(g_AotVoteMap), g_AotMap);
        g_AotVotePending = false;
        vote.DisplayVoteToAll(AOT_MISSION_VOTE_TIME);
        PrintToChatAll("[AOT] %N asks to switch the mission to %s: vote in the menu.", client, label);
    }
}

public int Menu_AotMissionVote(Menu menu, MenuAction action, int param1, int param2)
{
    if (action == MenuAction_End)
    {
        delete menu;
    }
    else if (action == MenuAction_VoteCancel)
    {
        PrintToChatAll("[AOT] The mission vote ended without a result; the mission stays.");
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
        }
        float needed = g_CvarAotMissionVotePercent.FloatValue;
        if (yes < needed)
        {
            PrintToChatAll("[AOT] The mission vote failed: %.0f%% yes, %.0f%% needed.", yes * 100.0, needed * 100.0);
        }
        else
        {
            PrintToChatAll("[AOT] The mission vote passed: %.0f%% yes.", yes * 100.0);
            ApplyAotVotedMission();
        }
    }
    return 0;
}

void ApplyAotVotedMission()
{
    if (!StrEqual(g_AotVoteMap, g_AotMap) || g_AotVoteMission[0] == '\0')
    {
        return;
    }
    if (IsAotWaveRunning())
    {
        g_AotVotePending = true;
        g_AotVotePassedAt = GetGameTime();
        PrintToChatAll("[AOT] A wave began during the vote: the mission switches when it ends.");
        return;
    }
    char mission[AOT_MAX_MISSION];
    strcopy(mission, sizeof(mission), g_AotVoteMission);
    SwitchAotMission(0, mission);
}

// An admin switched, or the vote's mission was loaded.
void CancelAotMissionVote()
{
    g_AotVotePending = false;
    g_AotVoteMission[0] = '\0';
}

public void OnAotMissionWaveEnd(Event event, const char[] name, bool dontBroadcast)
{
    if (g_AotVotePending)
    {
        // After TF2's own handling of the wave's end.
        CreateTimer(1.0, Timer_AotPendingMission, _, TIMER_FLAG_NO_MAPCHANGE);
    }
}

public Action Timer_AotPendingMission(Handle timer)
{
    if (!g_AotVotePending || GetGameTime() < g_AotVotePassedAt || !StrEqual(g_AotVoteMap, g_AotMap))
    {
        g_AotVotePending = false;
    }
    else if (!IsAotWaveRunning())
    {
        g_AotVotePending = false;
        ApplyAotVotedMission();
    }
    return Plugin_Stop;
}
