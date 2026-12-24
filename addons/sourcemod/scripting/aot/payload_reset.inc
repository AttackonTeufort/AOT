// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PAYLOAD_RESET_INCLUDED
    #endinput
#endif
#define _AOT_PAYLOAD_RESET_INCLUDED

// AOT: the map goes back to its start after a won wave, in every mode.
// Each wave starts from the map's own layout (map_rules.inc): its points, flags
// and doors, and on a payload map the cart, its checkpoints and the spawn rooms
// they open. The name of this file is from when only payload needed it.
//   - A moment after a won wave AOT puts all of it
//     back by itself (putback.inc): nobody spawns again, nothing is said,
//     the wave number and the upgrades are not touched, and each human gets
//     the money a round start would give (putback_money.inc).
//   - When that fails on a map, the round restarts in its place, the way a
//     lost wave restarts it, and the log says why: BLU wins with a full map
//     reset. TF2 then makes the cart, the points and the rooms again and
//     restores the checkpoint it took when the wave was won, so the wave
//     number, the money and the upgrades stay as they were at the win
//     (CPopulationManager::Initialize).
// Both happen:
//   - not after the mission's last wave, not once the next wave has started,
//     and not when the next wave is on another stage of the map. When a
//     payload map's cart never left its start and no point changed hands, only
//     the doors and the like are put back;
// The restart:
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
// A map's own script can clean up when TF2 fires scorestats_accumulated_update,
// taking it for the end of the round. In Mann vs. Machine TF2 fires it at a won
// wave (CPopulationManager::WaveEnd), and no round restart follows when AOT
// puts the map back: pl_citadel's script forgot the cart it moves itself, which
// then stood still for the rest of the mission. So where AOT puts the map back,
// that event goes to the players only.
// A wave won on the objective ends the same way (wave_finish.inc). Where that
// is not possible the round restarts by itself, and nothing happens here.
// Included from aot.sp.

// The round restarts this long after the won wave: TF2 has taken the wave's
// checkpoint and paid the wave's money by then.
#define AOT_CART_RESET_DELAY 2.0
// A cart this far along its track (0 to 1) has moved.
#define AOT_CART_MOVED 0.001
// The map can move it this far itself before the wave (Cactus Canyon's crane).
#define AOT_CART_SETUP 0.05
// TF2 caps a player's money here (CTFPlayer::AddCurrency).
#if !defined AOT_MAX_CURRENCY
    #define AOT_MAX_CURRENCY 30000
#endif

// AOT's restart is under way: from the round win to the next round start.
bool g_AotCartResetting;
// BLU's won wave moves the mission on with one of TF2's commands, which
// resets the mission and with it fires mvm_wave_failed (blu_attack.inc).
bool g_AotWonWaveMoving;
// This map could not be put back once: its rounds restart.
bool g_AotPutBackFailed;
// The round it was last put back in.
float g_AotPutBackRound;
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
    HookEventEx("scorestats_accumulated_update", OnAotScriptCleanup, EventHookMode_Pre);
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
    g_AotPutBackFailed = false;
    g_AotPayloadRoundAt = 0.0;
}

public void OnAotPayloadWaveWon(Event event, const char[] name, bool dontBroadcast)
{
    if (AreAotMapRulesWanted())
    {
        CreateTimer(AOT_CART_RESET_DELAY, Timer_AotCartReset, _, TIMER_FLAG_NO_MAPCHANGE);
    }
}

// Not on a map that keeps the round restart: there its script's cleanup is due.
public Action OnAotScriptCleanup(Event event, const char[] name, bool dontBroadcast)
{
    if (!AreAotMapRulesWanted() || g_AotThings == null || g_AotPutBackFailed)
    {
        return Plugin_Continue;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && !IsFakeClient(client))
        {
            event.FireToClient(client);
        }
    }
    AotTrace("aot_putback_script", "event=%s result=players_only", name);
    return Plugin_Handled;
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
    g_AotRecordAt = GetGameTime() + AOT_PUTBACK_RECORD_DELAY;
    // Not a matter of the put back, but this is AOT's round start (filter_guard.inc).
    GuardAotFilters();
}

public void OnAotPayloadResetWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    g_AotMissionWon = false;
    // A restart that never came must not hide the wave's own loss.
    g_AotCartResetting = false;
    if (g_AotThings == null)
    {
        // The map's first wave can come with no round start.
        RecordAotMap();
    }
    else if (g_AotPutBackRound != g_AotPayloadRoundAt && GetAotCartProgress() < AOT_CART_SETUP)
    {
        RefreshAotRecord();
    }
}

public Action Timer_AotCartReset(Handle timer)
{
    float progress = GetAotCartProgress();
    char skip[24];
    char why[96];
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
    // A map with no record keeps the round restart (g_AotRestartMaps): its cart
    // can be away from its start with no progress.
    else if (g_AotThings != null && IsAotCartRound() && progress < AOT_CART_MOVED && CheckAotPointsBack(why, sizeof(why)))
    {
        strcopy(skip, sizeof(skip), "cart_at_start");
        // The doors and the rest can have moved without the cart
        // (pl_rocketravine_b6's walkways, pl_escarpment_rc1's cart door).
        int made = RemakeAotThings(false);
        int things = PutAotThingsBack();
        int outputs = PutAotOutputsBack();
        AotTrace("aot_putback_things", "wave=%d made=%d things=%d outputs=%d", GetAotWave(), made, things, outputs);
    }
    if (skip[0] != '\0')
    {
        AotTrace("aot_cart_reset", "wave=%d progress=%.3f result=skipped reason=%s", GetAotWave(), progress, skip);
        return Plugin_Stop;
    }
    if (!g_AotPutBackFailed && PutAotMapBack(why, sizeof(why)))
    {
        g_AotPutBackRound = g_AotPayloadRoundAt;
        int paid = PutAotMoneyBack();
        AotTrace("aot_cart_reset", "wave=%d progress=%.3f result=put_back paid=%d", GetAotWave(), progress, paid);
        CreateTimer(AOT_PUTBACK_CHECK_DELAY, Timer_AotPutBackCheck, false, TIMER_FLAG_NO_MAPCHANGE);
        CreateTimer(AOT_PUTBACK_LAST_DELAY, Timer_AotPutBackCheck, true, TIMER_FLAG_NO_MAPCHANGE);
        return Plugin_Stop;
    }
    RestartAotForCart(progress, why);
    return Plugin_Stop;
}

// last: the map's own waiting relays are done by now.
public Action Timer_AotPutBackCheck(Handle timer, any last)
{
    char why[96];
    if (g_AotThings == null || g_AotCartResetting || IsAotWaveRunning() || GameRules_GetRoundState() != RoundState_BetweenRounds || g_AotPayloadRoundAt != g_AotPutBackRound)
    {
        return Plugin_Stop;
    }
    if (!CheckAotMapBack(last, why, sizeof(why)))
    {
        RestartAotForCart(GetAotCartProgress(), why);
    }
    else if (last)
    {
        AotTrace("aot_putback_done", "wave=%d", GetAotWave());
    }
    return Plugin_Stop;
}

// The map could not be put back: the round restarts.
void RestartAotForCart(float progress, const char[] why)
{
    if (!g_AotPutBackFailed)
    {
        g_AotPutBackFailed = true;
        LogMessage("AOT: %s cannot be put back between waves (%s); its round restarts after a won wave", g_AotMap, why);
    }
    int cash = CollectAotLeftoverCash();
    LogMessage("AOT: wave won on %s; the round restarts to put the map back: %s ($%d left on the ground goes to the team)", g_AotMap, why, cash);
    AotTrace("aot_cart_reset", "wave=%d progress=%.3f cash=%d result=restart", GetAotWave(), progress, cash);
    if (cash > 0)
    {
        PrintToChatAll("[AOT] Wave won! The map goes back to its start for the next wave. The $%d left on the ground is yours.", cash);
    }
    else
    {
        PrintToChatAll("[AOT] Wave won! The map goes back to its start for the next wave.");
    }
    g_AotCartResetting = true;
    if (!WinAotRoundForBlu())
    {
        g_AotCartResetting = false;
    }
}

// The cash RED has not picked up yet (the objective resource's world money,
// what TF2 shows as missed): taken off the map and counted as picked up by
// the team. Returns the amount.
// Applied once per server tick: the packs are removed only at the end of the
// frame and the world money drops with them, so a second call in the same
// frame (a stage change and a wave win together) would pay the same cash
// twice.
int g_AotLeftoverCashTick = -1;

int CollectAotLeftoverCash()
{
    int tick = GetGameTickCount();
    if (tick == g_AotLeftoverCashTick)
    {
        AotTrace("aot_leftover_cash", "result=ignored reason=same_tick tick=%d", tick);
        return 0;
    }
    g_AotLeftoverCashTick = tick;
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
    AotTrace("aot_leftover_cash", "result=collected cash=%d tick=%d", cash, tick);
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
