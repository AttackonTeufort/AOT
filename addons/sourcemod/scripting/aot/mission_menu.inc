// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// !mission and !missions: a menu of this map's missions, by tier, each player
// in their own language (texts.inc). A pick starts a vote, or switches at once
// for an admin (mission_vote.inc). Included from aot.sp.

// ---- sm_mission: the menu ----------------------------------------------------------

public Action Command_Mission(int client, int args)
{
    if (client == 0)
    {
        ReplyToCommand(client, "[AOT] sm_mission is a menu for players; the server uses sm_aot_missions and sm_aot_mission");
    }
    else if (!g_AotPlanned)
    {
        AotReply(client, "This map does not run AOT missions.");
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
        AotChat(client, "The mission menu could not open now. Close any other menu and type !missions again.");
    }
}

void ShowAotTierMenu(int client)
{
    OpenAotMissionMenu(BuildAotTierMenu(client), client);
}

// The menu of the tiers this map has missions of, in client's language.
Menu BuildAotTierMenu(int client)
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
    char missions[AOT_MENU_TITLE];
    char now[AOT_MENU_TITLE];
    AotText(client, missions, sizeof(missions), "Missions on %s", g_AotMap);
    AotText(client, now, sizeof(now), "Running: %s", running);
    menu.SetTitle("%s%s%s\n ", missions, AOT_GAP, now);
    char info[8];
    char text[128];
    char tier[64];
    for (int rank = 0; rank < sizeof(counts); rank++)
    {
        if (counts[rank] > 0)
        {
            IntToString(rank, info, sizeof(info));
            GetAotTierText(client, rank, tier, sizeof(tier));
            FormatEx(text, sizeof(text), "%s (%d)", tier, counts[rank]);
            menu.AddItem(info, text);
        }
    }
    if (entries.Length == 0)
    {
        AotText(client, text, sizeof(text), "This map has no mission to switch to.");
        menu.AddItem("", text, ITEMDRAW_DISABLED);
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
    OpenAotMissionMenu(BuildAotTierMissions(client, rank), client);
}

// A tier's name in client's language, in TF2's own words.
void GetAotTierText(int client, int rank, char[] text, int size)
{
    char tier[32];
    GetAotTierName(rank, tier, sizeof(tier));
    AotText(client, text, size, tier);
}

// The menu of one tier's missions; the running one cannot be picked.
Menu BuildAotTierMissions(int client, int rank)
{
    char tier[64];
    GetAotTierText(client, rank, tier, sizeof(tier));
    char missions[AOT_MENU_TITLE];
    AotText(client, missions, sizeof(missions), "Missions on %s", g_AotMap);
    Menu menu = new Menu(Menu_AotMissions);
    menu.SetTitle("%s%s%s\n ", missions, AOT_GAP, tier);
    menu.ExitBackButton = true;
    ArrayList entries = GetAotMenuMissions();
    AotCatalogEntry entry;
    char label[AOT_MISSION_LABEL];
    char text[192];
    char waves[48];
    char playing[48];
    AotText(client, playing, sizeof(playing), "running");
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
            AotText(client, waves, sizeof(waves), "waves: %d", entry.waves);
            FormatEx(text, sizeof(text), "%s (%s)", label, waves);
        }
        else
        {
            strcopy(text, sizeof(text), label);
        }
        if (running)
        {
            Format(text, sizeof(text), "%s, %s", text, playing);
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
        AotChat(client, "This map does not run AOT missions.");
    }
    else if (IsAotRunningMission(mission))
    {
        AotChat(client, "%s is already running.", label);
    }
    else if (!IsAotMissionOnMap(mission, g_AotMap))
    {
        // As typed, cut to what a mission's name can have.
        strcopy(label, sizeof(label), mission);
        AotChat(client, "%s is not a mission this map can run. Type !missions for the list.", label);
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
