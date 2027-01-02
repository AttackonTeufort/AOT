// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Attack on Teufort: Mann vs. Machine on normal TF2 maps.
//
// Drop aot.smx, configs/aot/ and the mission files in scripts/population on
// a TF2 server with SourceMod, and every normal map runs as Mann vs. Machine,
// with the mission its file in configs/aot/maps lists or else the default
// mission (aot_default_mission): AOT adds the MvM logic, robot
// spawns and upgrade stations while the map loads, loads the mission, and
// looks after the robots (giants that do not fit through a door, robots stuck
// in their spawn room, a marker to walk to on maps with no flag) and the
// Tank.
//
// AOT is extended without changing it: a map is added with one file
// (configs/aot/maps/<map>.ini, aot/map_file.inc), a mission with one
// population file, and other plugins talk to AOT through include/aot.inc.
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <profiler>
#include <sdkhooks>
#include <sdktools>
#include <tf2>
#include <tf2_stocks>
// Updater is optional: AOT loads without it (aot/auto_update.inc).
#undef REQUIRE_PLUGIN
#include <updater>
#define REQUIRE_PLUGIN

// aot.inc without the SharedPlugin block: this is the plugin itself.
#define AOT_PLUGIN
#include <aot>

#define AOT_VERSION "1.5.29"

#include "aot/core.inc"
#include "aot/texts.inc"
#include "aot/ini.inc"
#include "aot/map_file.inc"
#include "aot/mission_catalog.inc"
#include "aot/mission_names.inc"
#include "aot/objective.inc"
#include "aot/robot_reach.inc"
#include "aot/robot_join.inc"
#include "aot/red_intel.inc"
#include "aot/home_flag.inc"
#include "aot/marker_hide.inc"
#include "aot/spawn_names.inc"
#include "aot/spawn_catalog.inc"
#include "aot/spawns.inc"
#include "aot/spawn_spare.inc"
#include "aot/entities.inc"
#include "aot/map_load.inc"
#include "aot/map_mode.inc"
#include "aot/objective_info.inc"
#include "aot/missions.inc"
#include "aot/mission_tanks.inc"
#include "aot/mission_menu.inc"
#include "aot/mission_vote.inc"
#include "aot/robot_gatebots.inc"
#include "aot/nav.inc"
#include "aot/fit.inc"
#include "aot/nav_refresh.inc"
#include "aot/stuck_exits.inc"
#include "aot/stuck_places.inc"
#include "aot/stuck.inc"
#include "aot/tank.inc"
#include "aot/tank_names.inc"
#include "aot/tank_chain.inc"
#include "aot/tank_route.inc"
#include "aot/tank_live.inc"
#include "aot/tank_size.inc"
#include "aot/tank_points.inc"
#include "aot/tank_start.inc"
#include "aot/tank_scale.inc"
#include "aot/humans.inc"
#include "aot/bomb_pickup.inc"
#include "aot/bomb_effects.inc"
#include "aot/bomb_carrier.inc"
#include "aot/map_rules.inc"
#include "aot/setup_gates.inc"
#include "aot/blu_gates.inc"
#include "aot/blu_barrier.inc"
#include "aot/nav_distance.inc"
#include "aot/engineer_nests.inc"
#include "aot/spawn_room.inc"
#include "aot/payload_spawns.inc"
#include "aot/putback_record.inc"
#include "aot/putback_cart.inc"
#include "aot/putback.inc"
#include "aot/payload_reset.inc"
#include "aot/filter_guard.inc"
#include "aot/outcome.inc"
#include "aot/koth_clock.inc"
#include "aot/payload_watcher.inc"
#include "aot/payload_cart.inc"
#include "aot/goal_rd.inc"
#include "aot/goal_pd_pickup.inc"
#include "aot/goal_pd_zone.inc"
#include "aot/goal_pd_way.inc"
#include "aot/goal_pd_zone_old.inc"
#include "aot/goal_pd.inc"
#include "aot/goal_sd.inc"
#include "aot/goal_pass.inc"
#include "aot/goal_arena.inc"
#include "aot/goal_vsh.inc"
#include "aot/goal_zi.inc"
#include "aot/mode_goals.inc"
#include "aot/robot_goal.inc"
#include "aot/robot_spread.inc"
#include "aot/robot_spread_reach.inc"
#include "aot/cp_rules.inc"
#include "aot/bomb_deploy.inc"
#include "aot/bomb_deploy_copy.inc"
#include "aot/bomb_capture.inc"
#include "aot/stuck_field.inc"
#include "aot/defend_spawn.inc"
#include "aot/teams.inc"
#include "aot/teams_keep.inc"
#include "aot/team_side.inc"
#include "aot/map_swap.inc"
#include "aot/robot_team.inc"
#include "aot/human_sounds.inc"
#include "aot/giant_grow.inc"
#include "aot/robot_size.inc"
#include "aot/team_vote.inc"
#include "aot/team_portrait.inc"
#include "aot/blu_slots.inc"
#include "aot/blu_spawn.inc"
#include "aot/blu_rules.inc"
#include "aot/blu_pickups.inc"
#include "aot/blu_cash.inc"
#include "aot/putback_money.inc"
#include "aot/blu_upgrades.inc"
#include "aot/spawn_station.inc"
#include "aot/blu_free.inc"
#include "aot/blu_free_hold.inc"
#include "aot/blu_hud.inc"
#include "aot/payload_hud.inc"
#include "aot/blu_attack.inc"
#include "aot/attack_timer.inc"
#include "aot/clock_hud.inc"
#include "aot/announcer.inc"
#include "aot/attack_stages.inc"
#include "aot/attack_replay.inc"
#include "aot/map_parts.inc"
#include "aot/blu_guard.inc"
#include "aot/wave_end.inc"
#include "aot/wave_finish.inc"
#include "aot/point_lock.inc"
#include "aot/nav_lookouts.inc"
#include "aot/nav_climb_cut.inc"
#include "aot/mesh_point.inc"
#include "aot/side_live.inc"
#include "aot/modes.inc"
#include "aot/natives.inc"
#include "aot/dev.inc"
#include "aot/dev_check.inc"
#include "aot/auto_update.inc"
#include "aot/version.inc"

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
    g_CvarAotEnabled = CreateConVar("aot_enabled", "1", "Run normal maps as Mann vs. Machine (read while a map loads)", FCVAR_NOTIFY);
    g_CvarAotPopfile = CreateConVar("aot_popfile", "auto", "One mission for every map; auto runs each map's own (configs/aot/maps/<map>.ini)");
    g_CvarAotDefaultMission = CreateConVar("aot_default_mission", AOT_RANDOM_MISSION, "random: each map load picks a mission the map can run, also on maps whose file lists missions; a mission name: maps whose file lists none run it, the others their first; empty: those maps stay normal");
    g_CvarAotMarkerInterval = CreateConVar("aot_marker_interval", "25.0", "Seconds before the robots' marker moves to another RED player, on maps where they have nothing else to go for", _, true, 5.0);
    // CreateConVar keeps the value of a cvar that is already there, so an update at a map change would still show the old version.
    ConVar version = CreateConVar("aot_version", AOT_VERSION, "Attack on Teufort version", FCVAR_NOTIFY | FCVAR_DONTRECORD);
    version.SetString(AOT_VERSION);
    AutoExecConfig(true, "aot");

    g_AotPlanForward = new GlobalForward("AOT_OnPlanMission", ET_Hook, Param_String, Param_String, Param_Cell);
    g_AotLoadedForward = new GlobalForward("AOT_OnMissionLoaded", ET_Ignore, Param_String, Param_String);
    g_AotMapEditForward = new GlobalForward("AOT_OnMapEdit", ET_Ignore, Param_String);
    g_AotMarkerForward = new GlobalForward("AOT_OnRobotMarker", ET_Hook);
    g_AotTraceForward = new GlobalForward("AOT_OnTrace", ET_Ignore, Param_String, Param_String);

    InitAotTexts();
    InitAotObjectiveInfo();
    InitAotTank();
    InitAotNav();
    InitAotPlayModes();
    InitAotPayloadSpawns();
    InitAotPayloadReset();
    InitAotWallets();
    InitAotEngineerNests();
    InitAotDevCommands();
    InitAotVersion();
    InitAotModeGoals();
    InitAotCpRules();
    // Loaded while a map runs: that map was not changed at load, so it stays
    // as it is until the next map.
    char raw[PLATFORM_MAX_PATH];
    GetCurrentMap(raw, sizeof(raw));
    strcopy(g_AotMapFile, sizeof(g_AotMapFile), raw);
    NormalizeAotMapName(raw, g_AotMap, sizeof(g_AotMap));
    CreateTimer(AOT_TICK, Timer_AotTick, _, TIMER_REPEAT);
    InitAotAutoUpdate();
}

// Before the map's entities exist.
public void OnMapInit(const char[] mapName)
{
    ResetAotMap();
    FinishAotNavGenerate();
    strcopy(g_AotMapFile, sizeof(g_AotMapFile), mapName);
    NormalizeAotMapName(mapName, g_AotMap, sizeof(g_AotMap));
    // Before AOT's own edits: the mode of the map as it shipped (map_mode.inc).
    DetectAotMapMode(g_AotMap);
    AppendAotLogic(g_AotMap, mapName);
    ReadAotPutBackMap();
    ReadAotPayloadCart();
    UpdateAotObjective();
}

public void OnMapStart()
{
    PrecacheSound(AOT_MARKER_SOUND, true);
    OnAotMarkerHideMapStart();
    ForgetAotReachScript();
    StartAotBluBarrier();
}

public void OnConfigsExecuted()
{
    LogAotMapModeRules();
    StartAotMission();
    StartAotPlayModes();
    UpdateAotObjective();
}

public void OnClientDisconnect(int client)
{
    OnAotModesClientDisconnect(client);
}

public void OnMapEnd()
{
    RemoveAotMarker();
    SetAotNestRange(false);
    OnAotModesMapEnd();
    ResetAotModeGoals();
    ResetAotCpRules();
    ResetAotMap();
    UpdateAotObjective(true);
}

public void OnEntityCreated(int entity, const char[] classname)
{
    HandleAotTankEntityCreated(entity, classname);
    HandleAotSpareEntity(entity, classname);
    HandleAotMarkerEntityCreated(entity, classname);
    OnAotModesEntityCreated(entity, classname);
}

public void OnEntityDestroyed(int entity)
{
    OnAotPackDestroyed(entity);
    OnAotRdCoreDestroyed(entity);
}

void ResetAotMap()
{
    ForgetAotPopfileCheck();
    ForgetAotMapMode();
    g_AotPlanned = false;
    g_AotRuntime = false;
    g_AotRedIntelCount = 0;
    ResetAotHomeFlags();
    g_AotPopfile[0] = '\0';
    delete g_AotSpawnNames;
    ResetAotSpareSpawns();
    ResetAotPayloadSpawns();
    ResetAotPayloadReset();
    ResetAotWaveFinish();
    ResetAotPointLock();
    ResetAotNavLookouts();
    ResetAotNavClimb();
    ForgetAotExits();
    ForgetAotDefendAreas();
    ForgetAotEngineerNests();
    ForgetAotTankMission();
    ForgetAotPackTouch();
    ForgetAotFieldPlaces();
    ResetAotRecord();
    ResetAotAttackStages();
    // A vote passed on the last map is not for this one, nor for a later load
    // of the same map.
    CancelAotMissionVote();
    ForgetAotSideReload();
}

// The shared tick: each module runs at its own pace.
public Action Timer_AotTick(Handle timer)
{
    TickAotPlayModes();
    TickAotNav();
    if (!g_AotRuntime)
    {
        return Plugin_Continue;
    }
    TickAotSpawnPoints();
    TickAotPayloadSpawns();
    TickAotRecord();
    TickAotSpawnRoom();
    TickAotGiantFit();
    TickAotDefendSpawn();
    TickAotStuckRobots();
    TickAotFieldRobots();
    FindAotRedIntel();
    FindAotHomeFlags();
    TickAotMarker();
    TickAotTank();
    TickAotEngineerNests();
    TickAotSpawnStations();
    TickAotPayloadHud();
    return Plugin_Continue;
}
