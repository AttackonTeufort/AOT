// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_ATTACK_INCLUDED
    #endinput
#endif
#define _AOT_BLU_ATTACK_INCLUDED

// AOT: the humans attack as BLU. In team mode with the humans on BLU
// (team_side.inc), aot_blu_role decides what they do:
//   - attack (the default): the map keeps its own teams. The humans spawn in
//     BLU's base and play BLU's objective (push the cart, take RED's points,
//     hold the hill, carry RED's intel to BLU's zone), and the robots play
//     RED from RED's spawn rooms (spawns.inc, robot_team.inc), defending:
//     they walk to the marker on BLU's objective, or on a BLU human
//     (objective.inc). A Tank of the mission is BLU's: on a payload map it
//     goes along the cart's track for the humans, and the robots shoot it
//     down (tank_live.inc, robot_goal.inc).
//   - defend: the map loads with its teams swapped (map_swap.inc) and the
//     robots attack, as on RED.
// A wave of the mission is the defenders' wave, and Mann vs. Machine ends a
// wave only when its robots are gone or when the invaders (BLU) win the
// round. So with the humans attacking:
//   - killing every robot of the wave wins it, as TF2 makes it;
//   - completing the objective wins it too: AOT pays out the cash left on
//     the ground and has TF2 end the wave as won (wave_finish.inc). Nobody
//     spawns again and the map is put back (payload_reset.inc). When the next
//     wave is played on another stage of the map, or TF2 cannot end the wave,
//     AOT reports it as won itself (mvm_wave_complete, for AOT and other
//     plugins) and moves the mission on with TF2's own tf_mvm_jump_to_wave,
//     or ends it with tf_mvm_force_victory after the last wave: that restarts
//     the round. Both are cheat commands: AOT lifts the cheat flag for the
//     one call and puts it back, and sv_cheats stays 0;
//   - running out of time loses it: the map's own round timer runs in each
//     wave (attack_timer.inc), and at its end BLU wins the round, which is a
//     failed wave in Mann vs. Machine (outcome.inc), restarted from its
//     checkpoint.
// On a map with stages each wave is one stage (attack_stages.inc).
// Included from aot.sp.

#include "command_words.inc"

ConVar g_CvarAotBluRole;
// The objective that won the wave, for the frame that moves the mission on.
char g_AotAttackWonBy[8];

void InitAotBluAttack()
{
    g_CvarAotBluRole = CreateConVar("aot_blu_role", "attack", "Team mode with the humans on BLU: attack (BLU's own base and objective, the robots defend RED's) or defend (the map loads with its teams swapped and the robots attack)");
    g_CvarAotBluTankHealth = CreateConVar("aot_blu_tank_health", "0.35", "Attacking as BLU: share of its mission health BLU's Tank has, so that the robots can stop it (0.05-10)", _, true, 0.05, true, 10.0);
}

// Read while the map loads (map_load.inc): BLU's humans attack.
bool WantsAotBluAttack()
{
    char value[16];
    g_CvarAotBluRole.GetString(value, sizeof(value));
    TrimString(value);
    if (StrEqual(value, "defend", false))
    {
        return false;
    }
    if (!StrEqual(value, "attack", false))
    {
        LogError("AOT: aot_blu_role \"%s\" is not attack or defend; BLU's humans attack", value);
    }
    return true;
}

// ---- A won wave ---------------------------------------------------------------------

// BLU's humans completed the objective in the running wave (outcome.inc).
// The mission moves on a frame later, out of the capture's own call.
void WinAotAttackWave(const char[] objective)
{
    strcopy(g_AotAttackWonBy, sizeof(g_AotAttackWonBy), objective);
    StopAotAttackTimer();
    RequestFrame(Frame_AotAttackWaveWon);
}

public void Frame_AotAttackWaveWon()
{
    if (!IsAotWaveRunning())
    {
        AotTrace("aot_attack_won", "objective=%s wave=%d result=ignored reason=%s", g_AotAttackWonBy, GetAotWave(),
            GameRules_GetRoundState() == RoundState_TeamWin ? "round_over" : "no_wave");
        return;
    }
    int wave = GetAotWave();
    int waves = GetAotWaveCount();
    int cash = CollectAotLeftoverCash();
    // The humans' team: BLU attacking, or the defenders whose clock ran out
    // on a hill (koth_clock.inc).
    char team[8];
    strcopy(team, sizeof(team), GetAotTargetTeam() == view_as<int>(TFTeam_Red) ? "RED" : "BLU");
    if (wave < waves)
    {
        LogMessage("AOT: %s won wave %d of %d on %s (%s, $%d collected); wave %d is next", team, wave, waves, g_AotMap, g_AotAttackWonBy, cash, wave + 1);
        AotTrace("aot_attack_won", "objective=%s wave=%d next=%d cash=%d", g_AotAttackWonBy, wave, wave + 1, cash);
        PrintToChatAll("[AOT] Objective complete! %s wins wave %d. Get ready for wave %d.", team, wave, wave + 1);
    }
    else
    {
        LogMessage("AOT: %s won the last wave (%d) on %s (%s, $%d collected); the mission is complete", team, wave, g_AotMap, g_AotAttackWonBy, cash);
        AotTrace("aot_attack_won", "objective=%s wave=%d next=0 cash=%d", g_AotAttackWonBy, wave, cash);
        PrintToChatAll("[AOT] Objective complete! %s wins the last wave and the mission.", team);
    }
    if (wave < waves && HasAotStages() && GetAotStageOfWave(wave + 1) != GetAotStage())
    {
        // Another part of the map: only a round start loads it.
        AotTrace("aot_wave_finish", "wave=%d result=next_stage", wave);
        MoveAotWonWave(wave, "the next wave is on another stage");
        return;
    }
    char why[96];
    if (!FinishAotWave(wave, why, sizeof(why)))
    {
        AotTrace("aot_wave_finish", "wave=%d result=restart", wave);
        MoveAotWonWave(wave, why);
    }
}

// The won wave's old way on: TF2's commands, which restart the round.
void MoveAotWonWave(int wave, const char[] why)
{
    LogMessage("AOT: the round restarts after wave %d on %s: %s", wave, g_AotMap, why);
    FireAotWaveWonEvent("mvm_wave_complete");
    if (wave < GetAotWaveCount())
    {
        char next[8];
        IntToString(wave + 1, next, sizeof(next));
        AskAotStageForWave(wave + 1);
        RunAotCheatCommand("tf_mvm_jump_to_wave", next);
        return;
    }
    FireAotWaveWonEvent("mvm_mission_complete");
    RunAotCheatCommand("tf_mvm_force_victory", "");
}

int GetAotWaveCount()
{
    int objective = GetAotObjectiveResource();
    if (objective == -1 || !HasEntProp(objective, Prop_Send, "m_nMannVsMachineMaxWaveCount"))
    {
        return 0;
    }
    return GetEntProp(objective, Prop_Send, "m_nMannVsMachineMaxWaveCount");
}

// The event TF2 fires when the robots of a wave are gone, for the plugins
// that count won waves. Server side only: the clients' own panels follow
// TF2's wave change.
void FireAotWaveWonEvent(const char[] name)
{
    Event event = CreateEvent(name, true);
    if (event == null)
    {
        LogError("AOT: could not create %s on %s", name, g_AotMap);
        return;
    }
    if (StrEqual(name, "mvm_mission_complete"))
    {
        event.SetString("mission", g_AotPopfile);
    }
    else
    {
        event.SetBool("advanced", false);
    }
    event.Fire(true);
}

// One of TF2's cheat commands, run by the server with the cheat flag lifted
// for that call only. Both reset the mission, so TF2 says "wave failed" in the
// call; nobody is shown it (payload_reset.inc). False when the command does not
// exist, or when its argument is not one plain word (command_words.inc): the
// argument is quoted, and nothing else can ride along with it.
bool RunAotCheatCommand(const char[] command, const char[] args)
{
    if (args[0] != '\0' && !IsAotCommandWord(args))
    {
        LogError("AOT: %s is not run, its argument is not a plain name; the wave goes on", command);
        return false;
    }
    int flags = GetCommandFlags(command);
    if (flags == INVALID_FCVAR_FLAGS)
    {
        LogError("AOT: TF2 has no %s command; the wave goes on", command);
        return false;
    }
    SetCommandFlags(command, flags & ~FCVAR_CHEAT);
    g_AotWonWaveMoving = true;
    if (args[0] == '\0')
    {
        ServerCommand("%s", command);
    }
    else
    {
        ServerCommand("%s \"%s\"", command, args);
    }
    ServerExecute();
    g_AotWonWaveMoving = false;
    SetCommandFlags(command, flags);
    return true;
}
