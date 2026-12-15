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
//     (objective.inc). There is nothing for a Tank to push, so Tanks are
//     skipped (tank_route.inc).
//   - defend: the map loads with its teams swapped (map_swap.inc) and the
//     robots attack, as on RED.
// A wave of the mission is the defenders' wave, and Mann vs. Machine ends a
// wave only when its robots are gone or when the invaders (BLU) win the
// round. So with the humans attacking:
//   - killing every robot of the wave wins it, as TF2 makes it;
//   - completing the objective wins it too: AOT pays out the cash left on
//     the ground, reports the wave as won (mvm_wave_complete, for AOT and
//     other plugins) and moves the mission on to the next wave with TF2's own
//     tf_mvm_jump_to_wave, or ends it with tf_mvm_force_victory after the
//     last wave. Both are cheat commands: AOT lifts the cheat flag for the
//     one call and puts it back, and sv_cheats stays 0;
//   - running out of time loses it: each wave has aot_attack_time seconds,
//     shown to BLU over the money, and then BLU wins the round, which is a
//     failed wave in Mann vs. Machine (outcome.inc), restarted from its
//     checkpoint.
// Included from aot.sp.

// Where the clock shows, just over the money (blu_hud.inc).
#define AOT_ATTACK_HUD_Y 0.895
// The clock turns red with this many seconds left.
#define AOT_ATTACK_HUD_WARN 60

ConVar g_CvarAotBluRole;
ConVar g_CvarAotAttackTime;
Handle g_AotAttackHud;
// When the running wave's time is up; 0.0 when no clock runs.
float g_AotAttackEndsAt;
// The objective that won the wave, for the frame that moves the mission on.
char g_AotAttackWonBy[8];
bool g_AotAttackHudShown[MAXPLAYERS + 1];

void InitAotBluAttack()
{
    g_CvarAotBluRole = CreateConVar("aot_blu_role", "attack", "Team mode with the humans on BLU: attack (BLU's own base and objective, the robots defend RED's) or defend (the map loads with its teams swapped and the robots attack)");
    g_CvarAotAttackTime = CreateConVar("aot_attack_time", "480", "Attacking as BLU: seconds BLU has in each wave to complete the objective before the wave is lost (0: no limit)", _, true, 0.0);
    g_AotAttackHud = CreateHudSynchronizer();
    HookEvent("mvm_begin_wave", OnAotAttackWaveBegin, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_start", OnAotAttackClockStop, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", OnAotAttackClockStop, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", OnAotAttackClockStop, EventHookMode_PostNoCopy);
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

// ---- The wave's clock -------------------------------------------------------------

public void OnAotAttackWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    g_AotAttackEndsAt = 0.0;
    if (!IsAotBluAttack() || !IsAotMvmGame())
    {
        return;
    }
    int seconds = g_CvarAotAttackTime.IntValue;
    if (seconds > 0)
    {
        g_AotAttackEndsAt = GetGameTime() + float(seconds);
        PrintToChatAll("[AOT] Wave %d: BLU has %d:%02d to complete the objective. Or destroy every robot.", GetAotWave(), seconds / 60, seconds % 60);
    }
    AotTrace("aot_attack_clock", "wave=%d seconds=%d", GetAotWave(), seconds);
}

public void OnAotAttackClockStop(Event event, const char[] name, bool dontBroadcast)
{
    g_AotAttackEndsAt = 0.0;
}

// Seconds left in the running wave; -1 when no clock runs.
int GetAotAttackSecondsLeft()
{
    if (g_AotAttackEndsAt <= 0.0)
    {
        return -1;
    }
    float left = g_AotAttackEndsAt - GetGameTime();
    return left > 0.0 ? RoundToCeil(left) : 0;
}

// On the play modes' tick (modes.inc).
void TickAotAttackClock()
{
    int left = IsAotBluAttack() && IsAotWaveRunning() ? GetAotAttackSecondsLeft() : -1;
    ShowAotAttackClock(left);
    if (left != 0 || g_AotObjectiveReached)
    {
        return;
    }
    g_AotAttackEndsAt = 0.0;
    g_AotObjectiveReached = true;
    LogMessage("AOT: BLU's time ran out on %s in wave %d; the wave is lost", g_AotMap, GetAotWave());
    AotTrace("aot_attack_lost", "wave=%d", GetAotWave());
    PrintToChatAll("[AOT] Time is up! BLU did not complete the objective, so the wave starts again.");
    WinAotRoundForBlu();
}

void ShowAotAttackClock(int left)
{
    for (int client = 1; client <= MaxClients; client++)
    {
        bool show = left >= 0 && IsAotBluHuman(client) && TF2_GetPlayerClass(client) != TFClass_Unknown;
        if (!show)
        {
            if (g_AotAttackHudShown[client] && IsAotClient(client))
            {
                ClearSyncHud(client, g_AotAttackHud);
            }
            g_AotAttackHudShown[client] = false;
            continue;
        }
        if (left <= AOT_ATTACK_HUD_WARN)
        {
            SetHudTextParams(AOT_BLU_HUD_X, AOT_ATTACK_HUD_Y, AOT_BLU_HUD_HOLD, 255, 96, 80, 255, 0, 0.0, 0.0, 0.0);
        }
        else
        {
            SetHudTextParams(AOT_BLU_HUD_X, AOT_ATTACK_HUD_Y, AOT_BLU_HUD_HOLD, 235, 235, 235, 255, 0, 0.0, 0.0, 0.0);
        }
        ShowSyncHudText(client, g_AotAttackHud, "Time left %d:%02d", left / 60, left % 60);
        g_AotAttackHudShown[client] = true;
    }
}

void ForgetAotAttackClient(int client)
{
    g_AotAttackHudShown[client] = false;
}

// ---- A won wave ---------------------------------------------------------------------

// BLU's humans completed the objective in the running wave (outcome.inc).
// The mission moves on a frame later, out of the capture's own call.
void WinAotAttackWave(const char[] objective)
{
    strcopy(g_AotAttackWonBy, sizeof(g_AotAttackWonBy), objective);
    g_AotAttackEndsAt = 0.0;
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
    FireAotWaveWonEvent("mvm_wave_complete");
    if (wave < waves)
    {
        LogMessage("AOT: BLU won wave %d of %d on %s (%s, $%d collected); wave %d is next", wave, waves, g_AotMap, g_AotAttackWonBy, cash, wave + 1);
        AotTrace("aot_attack_won", "objective=%s wave=%d next=%d cash=%d", g_AotAttackWonBy, wave, wave + 1, cash);
        PrintToChatAll("[AOT] Objective complete! BLU wins wave %d. Get ready for wave %d.", wave, wave + 1);
        char next[8];
        IntToString(wave + 1, next, sizeof(next));
        RunAotCheatCommand("tf_mvm_jump_to_wave", next);
        return;
    }
    LogMessage("AOT: BLU won the last wave (%d) on %s (%s, $%d collected); the mission is complete", wave, g_AotMap, g_AotAttackWonBy, cash);
    AotTrace("aot_attack_won", "objective=%s wave=%d next=0 cash=%d", g_AotAttackWonBy, wave, cash);
    PrintToChatAll("[AOT] Objective complete! BLU wins the last wave and the mission.");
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
// call; nobody is shown it (payload_reset.inc). False when the command does not exist.
bool RunAotCheatCommand(const char[] command, const char[] args)
{
    int flags = GetCommandFlags(command);
    if (flags == INVALID_FCVAR_FLAGS)
    {
        LogError("AOT: TF2 has no %s command; the wave goes on", command);
        return false;
    }
    SetCommandFlags(command, flags & ~FCVAR_CHEAT);
    g_AotWonWaveMoving = true;
    ServerCommand("%s %s", command, args);
    ServerExecute();
    g_AotWonWaveMoving = false;
    SetCommandFlags(command, flags);
    return true;
}
