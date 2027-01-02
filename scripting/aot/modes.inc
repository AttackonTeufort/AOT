// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MODES_INCLUDED
    #endinput
#endif
#define _AOT_MODES_INCLUDED

// AOT: the play modes (humans.inc) reach every module through this file, in
// one place: their start, their per-client and per-map work, their tick, and
// what happens when the mode changes. These run on AOT maps and on mvm_ maps
// alike, unlike AOT's map tick, which runs on AOT maps only.
// Included from aot.sp.

GlobalForward g_AotModeForward;
float g_NextAotModeTickAt;

void InitAotPlayModes()
{
    InitAotHumans();
    InitAotBombCarriers();
    InitAotBombDeploy();
    InitAotMapRules();
    InitAotOutcome();
    InitAotTeams();
    InitAotTeamSide();
    InitAotPortraits();
    InitAotBluHud();
    InitAotBluAttack();
    InitAotAttackTimer();
    InitAotClockHud();
    InitAotAnnouncer();
    InitAotAttackStages();
    InitAotMapModeRound();
    InitAotBluSlots();
    InitAotBluSpawn();
    InitAotBluGates();
    InitAotBluFree();
    InitAotBotAttributesGuard();
    InitAotWaveEnd();
    InitAotWaveFinish();
    InitAotPointLock();
    InitAotNavLookouts();
    InitAotRobotTeam();
    InitAotHumanSounds();
    InitAotGiantGrow();
    InitAotDefendSpawn();
    g_AotModeForward = new GlobalForward("AOT_OnModeChanged", ET_Ignore, Param_Cell, Param_Cell);
    HookEvent("player_spawn", OnAotModesPlayerSpawn);
    HookEvent("mvm_wave_complete", OnAotModesWaveEnd, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", OnAotModesWaveEnd, EventHookMode_PostNoCopy);
    // Loaded while a map runs: its entities were made before the plugin
    // could see them.
    char classname[64];
    for (int entity = MaxClients + 1; entity < GetMaxEntities(); entity++)
    {
        if (IsValidEntity(entity) && GetEntityClassname(entity, classname, sizeof(classname)))
        {
            OnAotModesEntityCreated(entity, classname);
        }
    }
}

// Every entity as it is made (aot.sp's OnEntityCreated).
void OnAotModesEntityCreated(int entity, const char[] classname)
{
    HandleAotBluSpawnEntity(entity, classname);
    HandleAotBluRulesEntity(entity, classname);
    HandleAotPickupEntity(entity, classname);
    HandleAotGuardEntity(entity, classname);
    HandleAotWaveEndEntity(entity, classname);
    HandleAotPointLockEntity(entity, classname);
    HandleAotBombFlagEntity(entity, classname);
    HandleAotCaptureZoneEntity(entity, classname);
    HandleAotPortraitEntity(entity, classname);
    HandleAotRdEntity(entity, classname);
}

// The map ends (aot.sp's OnMapEnd), or the plugin unloads.
void OnAotModesMapEnd()
{
    RestoreAotRobotSlots();
    ResetAotRobotSizes();
    // The clock of an empty server stands still a moment after the map starts:
    // with a time left from the last map the next one would wait for a player.
    g_NextAotModeTickAt = 0.0;
    g_NextAotMapRulesAt = 0.0;
}

public void OnPluginEnd()
{
    // No OnMapEnd comes with an unload: what AOT holds on players and on the
    // map's entities goes back here, or it stays with nobody to undo it.
    CancelAotDeploys("unload");
    StopAotBombCarriers("unload");
    EndAotBluSpawnStates();
    RemoveAotMarker();
    // After OnMapEnd the map's entities are not there to look through.
    if (g_AotRuntime)
    {
        StopAotCpRules();
    }
    SetAotCpDecay(false);
    if (g_AotRuntime && g_AotTankCartParts != null && g_AotTankCartParts.Length > 0)
    {
        RestoreAotTankCart();
    }
    OnAotModesMapEnd();
    GiveBackAotSteps();
    OpenAotPoints();
    ResetAotPdZones();
    SetAotNestRange(false);
    // A mesh build left behind would keep sv_cheats on with nobody refused (nav.inc).
    FinishAotNavGenerate();
}

// Once the server configs have run, at every map.
void StartAotPlayModes()
{
    LoadAotModeFromCvar();
    StartAotBombCarriers();
    StartAotBombDeploy();
    StartAotTeams();
    StartAotTeamSide();
    UpdateAotRobotSlots();
    StartAotBluSpawn();
    StartAotBluCash();
    StartAotHumanSounds();
}

void OnAotModesClientDisconnect(int client)
{
    CancelAotDeploy(client, "disconnect");
    StopAotBombCarrier(client, "disconnect");
    ForgetAotBluRulesClient(client);
    ForgetAotBluSpawnClient(client);
    ForgetAotBluHold(client);
    ForgetAotBluFree(client);
    ForgetAotTeamsClient(client);
    ForgetAotTeamSideClient(client);
    ForgetAotPortraitClient(client);
    ForgetAotBluHudClient(client);
    ForgetAotTestHuman(client);
    ForgetAotHumanSoundsClient(client);
}

public void OnAotModesPlayerSpawn(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (client > 0)
    {
        ForgetAotFitLife(client);
        OnAotRobotSizeSpawn(client);
        OnAotGiantGrowSpawn(client);
        OnAotDefendSpawn(client);
    }
    RefreshAotTestHuman(client);
    if (IsAotClient(client))
    {
        OnAotRobotTeamSpawn(client);
        OnAotBluRulesPlayerSpawn(client);
        OnAotBluGatesPlayerSpawn(client);
        OnAotBluSpawnPlayerSpawn(client);
        OnAotBluFreePlayerSpawn(client);
        HintAotBluJoin(client);
        AnnounceAotHumanSide(client);
    }
}

public void OnAotModesWaveEnd(Event event, const char[] name, bool dontBroadcast)
{
    CancelAotDeploys("wave_end");
    StopAotBombCarriers("wave_end");
    ClearAotRedRobots(name);
    OnAotDefendSpawnWaveEnd(name);
    OnAotMapRulesWaveEnd(name);
    OnAotBluSpawnWaveEnd(name);
    OnAotRobotSizeWaveEnd();
    ApplyAotPendingMode();
}

// The shared tick for the play modes, on every Mann vs. Machine map.
void TickAotPlayModes()
{
    if (!IsAotMvmGame() || !AotDue(g_NextAotModeTickAt, AOT_TICK))
    {
        return;
    }
    TickAotMapRules();
    TickAotPointLock();
    TickAotTeams();
    TickAotRobotTeam();
    TickAotHumanSounds();
    UpdateAotRobotSlots();
    TickAotBluSpawn();
    TickAotBluBarrier();
    TickAotBluFree();
    SyncAotBluCash();
    TickAotBluHud();
    TickAotStages();
    TickAotAttackTimer();
    TickAotClockHud();
}

void OnAotModeChanged(int oldMode, int newMode)
{
    // Players and intel only in Mann vs. Machine: a normal match that runs as
    // the mode changes keeps its two teams of humans.
    bool mvm = IsAotMvmGame();
    if (mvm)
    {
        // g_AotMode is the new mode already: RED's robots of the old one leave.
        ClearAotRedRobots("mode");
        OnAotRobotTeamChanged();
    }
    OnAotTeamSideModeChanged(oldMode, newMode);
    if (mvm)
    {
        OnAotTeamsModeChanged(newMode);
    }
    Call_StartForward(g_AotModeForward);
    Call_PushCell(oldMode);
    Call_PushCell(newMode);
    Call_Finish();
}
