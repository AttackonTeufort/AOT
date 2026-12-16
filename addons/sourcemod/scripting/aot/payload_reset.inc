// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PAYLOAD_RESET_INCLUDED
    #endinput
#endif
#define _AOT_PAYLOAD_RESET_INCLUDED

// AOT: on a payload map the cart goes back to the start after a won wave.
// Each wave starts from the map's own layout (map_rules.inc). A payload map's
// cart, its checkpoints and the spawn rooms and doors they open cannot be put
// back one by one: the path_track and relay outputs fire only once. Only a
// round restart makes them again, and a lost wave is one (outcome.inc). Until
// 1.1.1 a won wave left the cart where the robots had pushed it, so the next
// wave started part way down the track (a tester's report). Now:
//   - a moment after a won wave, when the cart has moved, the round restarts
//     the way a lost wave restarts it: BLU wins with a full map reset. TF2
//     then makes the cart, the points and the rooms again and restores the
//     checkpoint it took when the wave was won, so the wave number, the money
//     and the upgrades stay as they were at the win (CPopulationManager::
//     Initialize);
//   - not after the mission's last wave, not once the next wave has started,
//     and not when the cart never left its start;
//   - nothing of a lost wave reaches the players: nobody lost anything. Mann
//     vs. Machine says "wave failed" four ways, and none is sent: the round
//     win's events and sounds, its MvM panel (pve_win_panel, the "wave
//     failed" screen), the population manager's mvm_wave_failed and its
//     MVMWaveFailed message (CPopulationManager::Initialize at the restart,
//     CMannVsMachineStats::RoundEvent_WaveEnd). Plugins still see
//     mvm_wave_failed; with no wave running they take it for a reset, as TF2
//     sends one after every mission reset. A chat line says why the round
//     restarts;
//   - cash still on the ground is the team's: the restart would delete it
//     (players lost their uncollected cash this way in 1.1.2). It is counted
//     as picked up between waves, as TF2 counts a late pickup, so every RED
//     player gets it now and again from TF2's sum at the round start.
// A wave won by the humans attacking as BLU restarts the round by itself
// (blu_attack.inc), so the cart is back already and nothing happens here.
// Included from aot.sp.

// The round restarts this long after the won wave: TF2 has taken the wave's
// checkpoint and paid the wave's money by then.
#define AOT_CART_RESET_DELAY 2.0
// A cart this far along its track (0 to 1) has moved.
#define AOT_CART_MOVED 0.001
// TF2 caps a player's money here (CTFPlayer::AddCurrency).
#if !defined AOT_MAX_CURRENCY
    #define AOT_MAX_CURRENCY 30000
#endif

// AOT's restart is under way: from the round win to the next round start.
bool g_AotCartResetting;
// BLU's won wave moves the mission on with one of TF2's commands, which
// resets the mission and with it fires mvm_wave_failed (blu_attack.inc).
bool g_AotWonWaveMoving;
// The mission is over: its last wave was won.
bool g_AotMissionWon;
// When the round last started.
float g_AotPayloadRoundAt;

void InitAotPayloadReset()
{
    HookEvent("mvm_wave_complete", OnAotPayloadWaveWon, EventHookMode_PostNoCopy);
    HookEvent("mvm_mission_complete", OnAotPayloadMissionWon, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_start", OnAotPayloadResetRoundStart, EventHookMode_PostNoCopy);
    HookEvent("mvm_begin_wave", OnAotPayloadResetWaveBegin, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_win", OnAotCartResetQuiet, EventHookMode_Pre);
    HookEvent("teamplay_win_panel", OnAotCartResetQuiet, EventHookMode_Pre);
    HookEvent("teamplay_broadcast_audio", OnAotCartResetQuiet, EventHookMode_Pre);
    HookEventEx("pve_win_panel", OnAotCartResetQuiet, EventHookMode_Pre);
    HookEventEx("mvm_wave_failed", OnAotCartResetQuiet, EventHookMode_Pre);
    UserMsg waveFailed = GetUserMessageId("MVMWaveFailed");
    if (waveFailed != INVALID_MESSAGE_ID)
    {
        HookUserMessage(waveFailed, OnAotCartResetWaveFailedMessage, true);
    }
}

void ResetAotPayloadReset()
{
    g_AotCartResetting = false;
    g_AotMissionWon = false;
    g_AotPayloadRoundAt = 0.0;
}

public void OnAotPayloadWaveWon(Event event, const char[] name, bool dontBroadcast)
{
    if (AreAotMapRulesWanted() && FindEntityByClassname(-1, "team_train_watcher") != -1)
    {
        CreateTimer(AOT_CART_RESET_DELAY, Timer_AotCartReset, _, TIMER_FLAG_NO_MAPCHANGE);
    }
}

// mvm_mission_complete comes with the last wave's mvm_wave_complete.
public void OnAotPayloadMissionWon(Event event, const char[] name, bool dontBroadcast)
{
    g_AotMissionWon = true;
}

public void OnAotPayloadResetRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    g_AotCartResetting = false;
    g_AotPayloadRoundAt = GetGameTime();
}

public void OnAotPayloadResetWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    g_AotMissionWon = false;
    // A restart that never came must not hide the wave's own loss.
    g_AotCartResetting = false;
}

public Action Timer_AotCartReset(Handle timer)
{
    float progress = GetAotCartProgress();
    char skip[24];
    if (!AreAotMapRulesWanted())
    {
        strcopy(skip, sizeof(skip), "not_aot");
    }
    else if (g_AotMissionWon)
    {
        strcopy(skip, sizeof(skip), "mission_won");
    }
    else if (IsAotWaveRunning() || GameRules_GetRoundState() != RoundState_BetweenRounds)
    {
        strcopy(skip, sizeof(skip), "not_between_waves");
    }
    else if (g_AotPayloadRoundAt > 0.0 && GetGameTime() - g_AotPayloadRoundAt < AOT_CART_RESET_DELAY + 0.5)
    {
        strcopy(skip, sizeof(skip), "round_restarted");
    }
    else if (IsAotSideSwitchDue())
    {
        // The switch restarts the round too (side_live.inc).
        strcopy(skip, sizeof(skip), "side_switch");
    }
    else if (IsAotStageChangeDue())
    {
        // The next stage's own restart puts the cart there (attack_stages.inc).
        strcopy(skip, sizeof(skip), "next_stage");
    }
    else if (progress < AOT_CART_MOVED)
    {
        strcopy(skip, sizeof(skip), "cart_at_start");
    }
    if (skip[0] != '\0')
    {
        AotTrace("aot_cart_reset", "wave=%d progress=%.3f result=skipped reason=%s", GetAotWave(), progress, skip);
        return Plugin_Stop;
    }
    int cash = CollectAotLeftoverCash();
    LogMessage("AOT: wave won on %s with the cart %.0f%% along its track; the round restarts to put the cart back ($%d left on the ground goes to the team)", g_AotMap, progress * 100.0, cash);
    AotTrace("aot_cart_reset", "wave=%d progress=%.3f cash=%d result=restart", GetAotWave(), progress, cash);
    if (cash > 0)
    {
        PrintToChatAll("[AOT] Wave won! The payload cart goes back to the start for the next wave. The $%d left on the ground is yours.", cash);
    }
    else
    {
        PrintToChatAll("[AOT] Wave won! The payload cart goes back to the start for the next wave.");
    }
    g_AotCartResetting = true;
    if (!WinAotRoundForBlu())
    {
        g_AotCartResetting = false;
    }
    return Plugin_Stop;
}

// The cash RED has not picked up yet (the objective resource's world money,
// what TF2 shows as missed): taken off the map and counted as picked up by
// the team. Returns the amount.
int CollectAotLeftoverCash()
{
    int resource = GetAotObjectiveResource();
    int cash = resource != -1 ? GetEntProp(resource, Prop_Send, "m_nMvMWorldMoney") : 0;
    if (cash <= 0 || !AddAotLastWaveCredits(cash))
    {
        return 0;
    }
    static const char packs[][] = {"item_currencypack_small", "item_currencypack_medium", "item_currencypack_large", "item_currencypack_custom"};
    for (int kind = 0; kind < sizeof(packs); kind++)
    {
        int pack = -1;
        while ((pack = FindEntityByClassname(pack, packs[kind])) != -1)
        {
            // A robot's red money was paid out when it dropped.
            if (!GetEntProp(pack, Prop_Send, "m_bDistributed"))
            {
                RemoveEntity(pack);
            }
        }
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && GetClientTeam(client) == GetAotDefendTeam())
        {
            int currency = GetEntProp(client, Prop_Send, "m_nCurrency") + cash;
            SetEntProp(client, Prop_Send, "m_nCurrency", currency > AOT_MAX_CURRENCY ? AOT_MAX_CURRENCY : currency);
        }
    }
    return cash;
}

// The farthest any cart of the map is along its track, 0 to 1.
float GetAotCartProgress()
{
    float best;
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (GetEntProp(watcher, Prop_Data, "m_bDisabled"))
        {
            continue;
        }
        float progress = GetEntPropFloat(watcher, Prop_Send, "m_flTotalProgress");
        if (progress > best)
        {
            best = progress;
        }
    }
    return best;
}

// The round win of AOT's restart is not shown or heard: the wave was won. Nor
// is the "wave failed" of the reset that comes with BLU's won wave.
public Action OnAotCartResetQuiet(Event event, const char[] name, bool dontBroadcast)
{
    if (g_AotCartResetting || (g_AotWonWaveMoving && StrEqual(name, "mvm_wave_failed")))
    {
        event.BroadcastDisabled = true;
        AotTrace("aot_cart_reset_quiet", "event=%s", name);
    }
    return Plugin_Continue;
}

public Action OnAotCartResetWaveFailedMessage(UserMsg msg_id, BfRead msg, const int[] players, int playersNum, bool reliable, bool init)
{
    if (!g_AotCartResetting && !g_AotWonWaveMoving)
    {
        return Plugin_Continue;
    }
    AotTrace("aot_cart_reset_quiet", "message=MVMWaveFailed");
    return Plugin_Handled;
}
