// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Example plugin built on Attack on Teufort: a menu of the missions the
// current map can run, from AOT's mission catalogue. Everybody may look
// (sm_missionlist, or !missionlist in chat); an admin who may change maps picks one
// and the map switches to it. AOT's own !missions menu does the same with a
// vote for players; this shows how to build one's own.
//
// It shows the part of AOT's API that deals with missions:
//   AOT_IsActive              is this an AOT map?
//   AOT_GetMapMissionCount    how many missions the map's file lists
//   AOT_GetMapMission         each of them, in the order of the file
//   AOT_GetCatalogCount       how many missions the catalogue lists
//   AOT_GetCatalogMission     each one's name, AOT_GetCatalogLabel its label,
//   AOT_GetCatalogTier        its tier, AOT_GetCatalogWaves its waves
//   AOT_IsMissionOnMap        whether this map can run it
//   AOT_GetMission            the one that runs now
//   AOT_LoadMission           switch to another one
//   AOT_OnMissionLoaded       told when a mission was loaded
//
// Build: spcomp aot_missions_menu.sp -i ../include -i <sourcemod>/scripting/include
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
// AOT is asked for only when it is loaded, so this plugin also loads on a
// server without aot.smx.
#undef REQUIRE_PLUGIN
#include <aot>

public Plugin myinfo =
{
    name = "AOT missions menu",
    author = "AOT contributors",
    description = "Example: list and switch the missions of an Attack on Teufort map",
    version = "1.1.1",
    url = ""
};

public void OnPluginStart()
{
    RegConsoleCmd("sm_missionlist", Command_Missions, "The missions this map can run");
}

// The map file's missions first, then the catalogue's that this map can run.
void AddMissions(Menu menu, const char[] map, const char[] running, bool maySwitch)
{
    char mission[AOT_MAX_MISSION];
    char label[64];
    char tier[8];
    for (int index = 0; index < AOT_GetMapMissionCount(map); index++)
    {
        AOT_GetMapMission(map, index, mission, sizeof(mission));
        AddMission(menu, mission, mission, "map file", 0, running, maySwitch);
    }
    // A server with an older AOT has no catalogue.
    if (GetFeatureStatus(FeatureType_Native, "AOT_GetCatalogCount") != FeatureStatus_Available)
    {
        return;
    }
    for (int index = 0; index < AOT_GetCatalogCount(); index++)
    {
        AOT_GetCatalogMission(index, mission, sizeof(mission));
        if (!AOT_IsMissionOnMap(mission, map) || (menu != null && HasMission(menu, mission)))
        {
            continue;
        }
        AOT_GetCatalogLabel(index, label, sizeof(label));
        AOT_GetCatalogTier(index, tier, sizeof(tier));
        AddMission(menu, mission, label, tier, AOT_GetCatalogWaves(index), running, maySwitch);
    }
}

bool HasMission(Menu menu, const char[] mission)
{
    char info[AOT_MAX_MISSION];
    for (int item = 0; item < menu.ItemCount; item++)
    {
        menu.GetItem(item, info, sizeof(info));
        if (StrEqual(info, mission, false))
        {
            return true;
        }
    }
    return false;
}

// To the menu, or to the server console when there is none.
void AddMission(Menu menu, const char[] mission, const char[] label, const char[] tier, int waves, const char[] running, bool maySwitch)
{
    bool current = StrEqual(mission, running, false);
    char text[128];
    FormatEx(text, sizeof(text), "%s [%s, %d waves]%s", label, tier, waves, current ? " (running)" : "");
    if (menu == null)
    {
        PrintToServer("[AOT] %s: %s", mission, text);
        return;
    }
    menu.AddItem(mission, text, (maySwitch && !current) ? ITEMDRAW_DEFAULT : ITEMDRAW_DISABLED);
}

public Action Command_Missions(int client, int args)
{
    if (!LibraryExists("aot") || !AOT_IsActive())
    {
        ReplyToCommand(client, "[AOT] This map does not run Attack on Teufort.");
        return Plugin_Handled;
    }
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    char running[AOT_MAX_MISSION];
    AOT_GetMission(running, sizeof(running));
    if (client == 0)
    {
        // The server console gets a list instead of a menu.
        AddMissions(null, map, running, false);
        PrintToServer("[AOT] %s runs %s", map, running);
        return Plugin_Handled;
    }
    bool maySwitch = CheckCommandAccess(client, "sm_map", ADMFLAG_CHANGEMAP);
    Menu menu = new Menu(Menu_Missions);
    menu.SetTitle("Missions on %s", map);
    AddMissions(menu, map, running, maySwitch);
    if (menu.ItemCount == 0)
    {
        menu.AddItem("", "This map has no mission to switch to", ITEMDRAW_DISABLED);
    }
    menu.Display(client, 30);
    return Plugin_Handled;
}

public int Menu_Missions(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
    }
    else if (action == MenuAction_Select)
    {
        char mission[AOT_MAX_MISSION];
        menu.GetItem(item, mission, sizeof(mission));
        // AOT checks the mission's files first; a broken one leaves the
        // running mission as it is.
        if (!AOT_LoadMission(mission))
        {
            PrintToChat(client, "[AOT] %s could not be loaded; the server's error log says why.", mission);
        }
    }
    return 0;
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    PrintToChatAll("[AOT] Mission: %s", popfile);
}
