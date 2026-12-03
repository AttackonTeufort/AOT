// Example plugin built on Attack on Teufort: a menu of the missions the
// current map can run. Everybody may look (sm_missions, or !missions in
// chat); an admin who may change maps picks one and the map switches to it.
//
// It shows the part of AOT's API that deals with maps and missions:
//   AOT_IsActive             is this an AOT map?
//   AOT_GetMapMissionCount   how many missions the map's file lists
//   AOT_GetMapMission        each of them, the start mission first
//   AOT_GetMission           the one that runs now
//   AOT_LoadMission          switch to another one
//   AOT_OnMissionLoaded      told when a mission was loaded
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
    version = "1.0.0",
    url = ""
};

public void OnPluginStart()
{
    RegConsoleCmd("sm_missions", Command_Missions, "The missions this map can run");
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
    int count = AOT_GetMapMissionCount(map);
    if (client == 0)
    {
        // The server console gets a list instead of a menu.
        char name[AOT_MAX_MISSION];
        for (int index = 0; index < count; index++)
        {
            AOT_GetMapMission(map, index, name, sizeof(name));
            PrintToServer("[AOT] %d. %s%s", index + 1, name, StrEqual(name, running, false) ? " (running)" : "");
        }
        PrintToServer("[AOT] %s lists %d missions and runs %s", map, count, running);
        return Plugin_Handled;
    }
    bool maySwitch = CheckCommandAccess(client, "sm_map", ADMFLAG_CHANGEMAP);
    Menu menu = new Menu(Menu_Missions);
    menu.SetTitle("Missions on %s", map);
    char mission[AOT_MAX_MISSION];
    char label[AOT_MAX_MISSION + 16];
    for (int index = 0; index < count; index++)
    {
        AOT_GetMapMission(map, index, mission, sizeof(mission));
        bool current = StrEqual(mission, running, false);
        FormatEx(label, sizeof(label), "%s%s", mission, current ? " (running)" : "");
        menu.AddItem(mission, label, (maySwitch && !current) ? ITEMDRAW_DEFAULT : ITEMDRAW_DISABLED);
    }
    if (count == 0)
    {
        menu.AddItem("", "This map's file lists no missions", ITEMDRAW_DISABLED);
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
