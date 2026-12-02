// Attack on Teufort: Mann vs. Machine on normal TF2 maps.
//
// Drop aot.smx, configs/aot/ and the mission files in scripts/population on
// a TF2 server with SourceMod, and every map listed in configs/aot/popfiles.cfg
// runs as Mann vs. Machine: AOT adds the MvM logic, robot spawns and upgrade
// stations while the map loads, loads the mission, and looks after the robots
// (giants that do not fit through a door, robots stuck in their spawn room, a
// marker to walk to on maps with no flag) and the Tank. Other plugins talk to
// it through include/aot.inc.
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdkhooks>
#include <sdktools>
#include <tf2>
#include <tf2_stocks>

// aot.inc without the SharedPlugin block: this is the plugin itself.
#define AOT_PLUGIN
#include <aot>

#define AOT_VERSION "1.0.0"

#include "aot/core.inc"
#include "aot/objective.inc"
#include "aot/spawn_names.inc"
#include "aot/spawn_catalog.inc"
#include "aot/spawns.inc"
#include "aot/spawn_spare.inc"
#include "aot/entities.inc"
#include "aot/map_load.inc"
#include "aot/missions.inc"
#include "aot/fit.inc"
#include "aot/stuck_exits.inc"
#include "aot/stuck.inc"
#include "aot/tank.inc"
#include "aot/tank_names.inc"
#include "aot/tank_chain.inc"
#include "aot/tank_route.inc"
#include "aot/tank_nav.inc"
#include "aot/tank_nav_route.inc"
#include "aot/tank_live.inc"
#include "aot/humans.inc"
#include "aot/bomb_pickup.inc"
#include "aot/bomb_effects.inc"
#include "aot/bomb_carrier.inc"
#include "aot/map_rules.inc"
#include "aot/outcome.inc"
#include "aot/koth_clock.inc"
#include "aot/robot_goal.inc"
#include "aot/bomb_deploy.inc"
#include "aot/bomb_deploy_copy.inc"
#include "aot/bomb_capture.inc"
#include "aot/teams.inc"
#include "aot/teams_keep.inc"
#include "aot/blu_slots.inc"
#include "aot/blu_spawn.inc"
#include "aot/blu_rules.inc"
#include "aot/blu_pickups.inc"
#include "aot/blu_cash.inc"
#include "aot/blu_upgrades.inc"
#include "aot/blu_guard.inc"
#include "aot/modes.inc"
#include "aot/natives.inc"

public Plugin myinfo =
{
    name = "Attack on Teufort",
    author = "AOT contributors",
    description = "Mann vs. Machine on normal TF2 maps",
    version = AOT_VERSION,
    url = ""
};

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int errMax)
{
    if (GetEngineVersion() != Engine_TF2)
    {
        strcopy(error, errMax, "Attack on Teufort runs on Team Fortress 2 only");
        return APLRes_Failure;
    }
    RegisterAotNatives();
    RegPluginLibrary("aot");
    return APLRes_Success;
}

public void OnPluginStart()
{
    g_CvarAotEnabled = CreateConVar("aot_enabled", "1", "Run the maps in configs/aot/popfiles.cfg as Mann vs. Machine (read while a map loads)", FCVAR_NOTIFY);
    g_CvarAotPopfile = CreateConVar("aot_popfile", "auto", "Mission for every AOT map; auto reads configs/aot/popfiles.cfg");
    g_CvarAotMarkerInterval = CreateConVar("aot_marker_interval", "25.0", "Seconds before the robots' marker moves to another RED player on maps with no flag", _, true, 5.0);
    CreateConVar("aot_version", AOT_VERSION, "Attack on Teufort version", FCVAR_NOTIFY | FCVAR_DONTRECORD);
    AutoExecConfig(true, "aot");

    g_AotPlanForward = new GlobalForward("AOT_OnPlanMission", ET_Hook, Param_String, Param_String, Param_Cell);
    g_AotLoadedForward = new GlobalForward("AOT_OnMissionLoaded", ET_Ignore, Param_String, Param_String);
    g_AotMarkerForward = new GlobalForward("AOT_OnRobotMarker", ET_Hook);
    g_AotTraceForward = new GlobalForward("AOT_OnTrace", ET_Ignore, Param_String, Param_String);

    InitAotTank();
    InitAotPlayModes();
    // Loaded while a map runs: that map was not changed at load, so it stays
    // as it is until the next map.
    char raw[PLATFORM_MAX_PATH];
    GetCurrentMap(raw, sizeof(raw));
    NormalizeAotMapName(raw, g_AotMap, sizeof(g_AotMap));
    CreateTimer(AOT_TICK, Timer_AotTick, _, TIMER_REPEAT);
}

// Before the map's entities exist.
public void OnMapInit(const char[] mapName)
{
    ResetAotMap();
    NormalizeAotMapName(mapName, g_AotMap, sizeof(g_AotMap));
    AppendAotLogic(g_AotMap);
}

public void OnMapStart()
{
    PrecacheSound(AOT_MARKER_SOUND, true);
}

public void OnConfigsExecuted()
{
    StartAotMission();
    StartAotPlayModes();
}

public void OnClientDisconnect(int client)
{
    OnAotModesClientDisconnect(client);
}

public void OnMapEnd()
{
    RemoveAotMarker();
    OnAotModesMapEnd();
    ResetAotMap();
}

public void OnEntityCreated(int entity, const char[] classname)
{
    HandleAotTankEntityCreated(entity, classname);
    HandleAotSpareEntity(entity, classname);
    OnAotModesEntityCreated(entity, classname);
}

void ResetAotMap()
{
    g_AotPlanned = false;
    g_AotRuntime = false;
    g_AotPopfile[0] = '\0';
    delete g_AotSpawnNames;
    ResetAotSpareSpawns();
}

// The shared tick: each module runs at its own pace.
public Action Timer_AotTick(Handle timer)
{
    TickAotPlayModes();
    if (!g_AotRuntime)
    {
        return Plugin_Continue;
    }
    TickAotSpawnPoints();
    TickAotGiantFit();
    TickAotStuckRobots();
    TickAotMarker();
    TickAotTank();
    return Plugin_Continue;
}
