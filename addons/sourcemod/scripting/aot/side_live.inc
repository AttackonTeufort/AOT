// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_SIDE_LIVE_INCLUDED
    #endinput
#endif
#define _AOT_SIDE_LIVE_INCLUDED

// AOT: switching the humans between RED and an attacking BLU while the map
// runs (team mode, team_side.inc). Until 1.5.0 every switch loaded the map
// again, and the mission started over from wave 1.
// RED defending and BLU attacking play the same map with the same teams; only
// the robots' side differs. So:
//   - a map that loads in team mode gets the robot spawn points of both sides
//     in its entity list, each with a Hammer ID that says whose they are
//     (spawns.inc);
//   - TF2 makes every entity of the map again at a round start. As it makes
//     them, the points of the side not played are dropped, before TF2 reads
//     the mission and looks up its spawn names;
//   - a switch turns the side over, moves the humans to the other team with
//     their class, and restarts the round with TF2's own jump to the wave the
//     mission is at. The jump keeps the wave, the credits and the upgrades,
//     puts the cart, points and gates back, and lets the round wait for the
//     players.
// A switch happens between waves only: it waits for a running wave, for the
// wave's checkpoint and for TF2's own restart after a lost one.
// A BLU that defends (aot_blu_role defend) plays the map with its teams
// swapped, which only a load can do (map_swap.inc).
// Included from aot.sp.

// The round gets this long after a wave's end or a round start.
#define AOT_SIDE_SWITCH_DELAY 3.0
#define AOT_OFF_SPAWN_NAME "aot_off"

float g_AotSideReadyAt;
// The mission was won: TF2 ends the map or starts the mission over first.
bool g_AotSideMissionOver;

void InitAotSideLive()
{
    HookEvent("teamplay_round_start", OnAotSideRoundStart, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", OnAotSideWaveEnd, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", OnAotSideWaveEnd, EventHookMode_PostNoCopy);
    HookEvent("mvm_mission_complete", OnAotSideMissionOver, EventHookMode_PostNoCopy);
}

// A new map (team_side.inc).
void StartAotSideLive()
{
    g_AotSideReadyAt = GetGameTime() + AOT_SIDE_SWITCH_DELAY;
    g_AotSideMissionOver = false;
}

public void OnAotSideRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    g_AotSideMissionOver = false;
    g_AotSideReadyAt = GetGameTime() + AOT_SIDE_SWITCH_DELAY;
}

public void OnAotSideWaveEnd(Event event, const char[] name, bool dontBroadcast)
{
    g_AotSideReadyAt = GetGameTime() + AOT_SIDE_SWITCH_DELAY;
}

public void OnAotSideMissionOver(Event event, const char[] name, bool dontBroadcast)
{
    g_AotSideMissionOver = true;
}

// ---- The spawn points of both sides -------------------------------------------------

// While the map loads, its side decided (map_load.inc): the other side's robot
// spawn points are added too.
bool CanAotLoadBothSides()
{
    char value[16];
    g_CvarAotMode.GetString(value, sizeof(value));
    return !g_AotMapSwapped && g_AotNavOtherSide && ParseAotMode(value) == AOT_MODE_TEAM && IsAotBotAttributesGuarded() && WantsAotBluAttack();
}

// A spawn point as TF2 makes it: one for robots on the team they do not play
// goes. With the robots on RED the map's own robot points go too, and those a
// plugin placed: they are in BLU's base. TF2 removes it at the end of the
// frame, so it loses its name and is switched off now.
bool DropAotOtherSideSpawn(int entity)
{
    int hammer = GetEntProp(entity, Prop_Data, "m_iHammerID");
    int side = GetAotSpawnIdSide(hammer);
    if (side == 0)
    {
        char name[64];
        GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
        if (!IsAotBluAttack() || hammer == 0 || strncmp(name, "spawnbot", 8, false) != 0)
        {
            return false;
        }
    }
    else if (side == GetAotRobotTeam() || g_AotMapSwapped)
    {
        // A swapped map's points changed team with it and all stay.
        return false;
    }
    DispatchKeyValue(entity, "targetname", AOT_OFF_SPAWN_NAME);
    SetEntProp(entity, Prop_Data, "m_bDisabled", 1);
    RemoveEntity(entity);
    return true;
}

// ---- The switch -------------------------------------------------------------------

// The humans can go to this side without loading the map again.
bool CanAotSwitchLive(int side)
{
    return g_AotBothSides && IsAotTeamMode() && IsAotMvmGame() && (side == view_as<int>(TFTeam_Red) || WantsAotBluAttack());
}

// A live switch waits for its moment, and will restart the round.
bool IsAotSideSwitchDue()
{
    return g_AotPendingSide != 0 && g_AotPendingSide != g_AotHumanSide && CanAotSwitchLive(g_AotPendingSide);
}

// Between waves, with no restart of TF2's or AOT's own on its way.
bool IsAotSideSwitchTime()
{
    return GameRules_GetRoundState() == RoundState_BetweenRounds && !g_AotSideMissionOver && !g_AotCartResetting && GetGameTime() >= g_AotSideReadyAt;
}

void SwitchAotSideLive(int side)
{
    int wave = GetAotWave();
    bool attack = side == view_as<int>(TFTeam_Blue);
    char name[8];
    GetAotSideName(side, name, sizeof(name));
    ClearAotRedRobots("side");
    int cash = CollectAotLeftoverCash();
    if (!attack)
    {
        // The robots attack from the map's first stage.
        AskAotFirstStage();
    }
    g_AotBluAttack = attack;
    g_AotHumanSide = side;
    if (attack)
    {
        AskAotSideStage(wave);
    }
    // With the new side set, so each goes to the right team and money.
    MoveAotHumansToSide(false);
    UpdateAotRobotSlots();
    OnAotRobotTeamChanged();
    for (int client = 1; client <= MaxClients; client++)
    {
        g_AotSideAnnounced[client] = false;
    }
    LogMessage("AOT: the humans switch to %s on %s; the round restarts at wave %d", name, g_AotMap, wave);
    AotTrace("side_live", "side=%d attack=%d wave=%d cash=%d", side, attack, wave, cash);
    PrintToChatAll("[AOT] Humans play %s now. The mission goes on at wave %d, with your credits and upgrades.", name, wave);
    char value[8];
    IntToString(wave, value, sizeof(value));
    RunAotCheatCommand("tf_mvm_jump_to_wave", value);
}

// On a map with stages (attack_stages.inc) an attacking BLU plays one stage a
// wave; the robots always attack the first.
void AskAotFirstStage()
{
#if defined _AOT_ATTACK_STAGES_INCLUDED
    if (HasAotStages())
    {
        AskAotStage(0);
    }
#endif
}

void AskAotSideStage(int wave)
{
#if defined _AOT_ATTACK_STAGES_INCLUDED
    FindAotStages();
    AskAotStageForWave(wave);
#else
    #pragma unused wave
#endif
}
