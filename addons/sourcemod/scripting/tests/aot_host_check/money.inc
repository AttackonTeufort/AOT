// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_MONEY_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_MONEY_INCLUDED

// The AOT host check: the humans' money.
//  - Cash left on the ground when wave 1 is won goes to the team. The ground
//    is the objective resource's world money (what TF2 shows as missed),
//    read at the win, MONEY_LATE seconds after it and when the play ends;
//    the gain is the stand-in's money since the win:
//    [HOSTCHECK] WAVECASH map=<map> ground=<at the win> packs=<packs on the
//                map at the win> late_ground=<n> late_gain=<n>
//                end_ground=<n> end_gain=<n>
//  - A mission change takes the upgrades back and gives the mission's
//    starting money. Before the map is left, the stand-in's mission is
//    loaded (AOT_LoadMission, as a mission vote does) with nothing bought,
//    which gives the starting money; then the stand-in buys every body
//    upgrade it can with MONEY_SPEND, and the same mission is loaded again:
//    [HOSTCHECK] UPGRADES map=<map> mission=<loaded> start=<money after the
//                first load> bought=<purchases> spent=<money>
//                speed=<base>-><upgraded>-><after the second load>
//                after=<money after the second load> ok=<0|1>
//    ok: something was bought, the money is the starting money again and
//    the speed is back to the base.
// Included from aot_host_check.sp after play.inc.

#define MONEY_LATE 5
#define MONEY_SPEND 20000
#define MONEY_UPGRADES 80
#define MONEY_LOAD_WAIT 8.0

int g_CashGround = -1;
int g_CashPacks;
int g_CashMoney;
int g_CashLateGround = -1;
int g_CashLateGain;
// 0 not started, 1 running, 2 done on this map.
int g_UpgradeState;
char g_UpgradeMission[AOT_MAX_MISSION];
int g_UpgradeStart;
int g_UpgradeBought;
int g_UpgradeSpent;
float g_UpgradeSpeed[3];

#include "ends.inc"

void ResetMoney()
{
    g_CashGround = -1;
    g_CashPacks = 0;
    g_CashMoney = 0;
    g_CashLateGround = -1;
    g_CashLateGain = 0;
    g_UpgradeState = 0;
}

int WorldMoney()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    return resource == -1 ? -1 : GetEntProp(resource, Prop_Send, "m_nMvMWorldMoney");
}

int CountCashPacks()
{
    static const char packs[][] = {"item_currencypack_small", "item_currencypack_medium", "item_currencypack_large", "item_currencypack_custom"};
    int count = 0;
    for (int kind = 0; kind < sizeof(packs); kind++)
    {
        int pack = -1;
        while ((pack = FindEntityByClassname(pack, packs[kind])) != -1)
        {
            count += GetEntProp(pack, Prop_Send, "m_bDistributed") ? 0 : 1;
        }
    }
    return count;
}

int StandInMoney()
{
    int standIn = StandIn();
    return standIn > 0 ? GetEntProp(standIn, Prop_Send, "m_nCurrency") : 0;
}

// From mvm_wave_complete.
void MoneyWaveWon()
{
    if (g_CashGround == -1)
    {
        g_CashGround = WorldMoney();
        g_CashPacks = CountCashPacks();
        g_CashMoney = StandInMoney();
    }
}

// Each second after the win.
void MoneyTick(int ticks)
{
    if (ticks == MONEY_LATE && g_CashGround != -1)
    {
        g_CashLateGround = WorldMoney();
        g_CashLateGain = StandInMoney() - g_CashMoney;
    }
}

void PrintWaveCash(const char[] map)
{
    if (g_CashGround == -1)
    {
        return;
    }
    PrintToServer("[HOSTCHECK] WAVECASH map=%s ground=%d packs=%d late_ground=%d late_gain=%d end_ground=%d end_gain=%d",
        map, g_CashGround, g_CashPacks, g_CashLateGround, g_CashLateGain, WorldMoney(), StandInMoney() - g_CashMoney);
}

// From LeaveMap: true while the upgrade check runs; it calls LeaveMap again.
bool StartUpgrades()
{
    if (g_UpgradeState != 0)
    {
        return g_UpgradeState == 1;
    }
    g_UpgradeState = 2;
    int standIn = StandIn();
    if (standIn <= 0 ||!AOT_GetMission(g_UpgradeMission, sizeof(g_UpgradeMission)) || !AOT_LoadMission(g_UpgradeMission))
    {
        return false;
    }
    g_UpgradeState = 1;
    CreateTimer(MONEY_LOAD_WAIT, Timer_UpgradeBuy, _, TIMER_FLAG_NO_MAPCHANGE);
    return true;
}

void SendUpgradeCommand(int client, const char[] name, int upgrade)
{
    KeyValues kv = new KeyValues(name);
    if (upgrade >= 0)
    {
        kv.JumpToKey("Upgrade", true);
        kv.SetNum("itemslot", -1);
        kv.SetNum("Upgrade", upgrade);
        kv.SetNum("count", 1);
        kv.GoBack();
    }
    FakeClientCommandKeyValues(client, kv);
    delete kv;
}

int StandInAlive()
{
    int standIn = StandIn();
    if (standIn > 0 && !IsPlayerAlive(standIn))
    {
        TF2_RespawnPlayer(standIn);
    }
    return standIn;
}

public Action Timer_UpgradeBuy(Handle timer)
{
    int standIn = StandInAlive();
    if (standIn <= 0)
    {
        return EndUpgrades(standIn);
    }
    g_UpgradeStart = GetEntProp(standIn, Prop_Send, "m_nCurrency");
    g_UpgradeSpeed[0] = GetEntPropFloat(standIn, Prop_Send, "m_flMaxspeed");
    g_UpgradeBought = BuyUpgrades(standIn);
    g_UpgradeSpent = MONEY_SPEND - GetEntProp(standIn, Prop_Send, "m_nCurrency");
    CreateTimer(1.0, Timer_UpgradeReload, _, TIMER_FLAG_NO_MAPCHANGE);
    return Plugin_Stop;
}

// Every body upgrade the stand-in can buy with MONEY_SPEND; how many it bought.
int BuyUpgrades(int standIn)
{
    int bought = 0;
    SetEntProp(standIn, Prop_Send, "m_nCurrency", MONEY_SPEND);
    SetEntProp(standIn, Prop_Send, "m_bInUpgradeZone", 1);
    SendUpgradeCommand(standIn, "MvM_UpgradesBegin", -1);
    for (int upgrade = 0; upgrade < MONEY_UPGRADES; upgrade++)
    {
        int before = GetEntProp(standIn, Prop_Send, "m_nCurrency");
        SendUpgradeCommand(standIn, "MVM_Upgrade", upgrade);
        bought += GetEntProp(standIn, Prop_Send, "m_nCurrency") < before ? 1 : 0;
    }
    KeyValues done = new KeyValues("MvM_UpgradesDone");
    done.SetNum("num_upgrades", bought);
    FakeClientCommandKeyValues(standIn, done);
    delete done;
    SetEntProp(standIn, Prop_Send, "m_bInUpgradeZone", 0);
    return bought;
}

public Action Timer_UpgradeReload(Handle timer)
{
    int standIn = StandInAlive();
    if (standIn <= 0)
    {
        return EndUpgrades(standIn);
    }
    g_UpgradeSpeed[1] = GetEntPropFloat(standIn, Prop_Send, "m_flMaxspeed");
    SetEntProp(standIn, Prop_Send, "m_bInUpgradeZone", 0);
    if (!AOT_LoadMission(g_UpgradeMission))
    {
        return EndUpgrades(0);
    }
    CreateTimer(MONEY_LOAD_WAIT, Timer_UpgradeRead, _, TIMER_FLAG_NO_MAPCHANGE);
    return Plugin_Stop;
}

public Action Timer_UpgradeRead(Handle timer)
{
    return EndUpgrades(StandInAlive());
}

Action EndUpgrades(int standIn)
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    int after = -1;
    g_UpgradeSpeed[2] = -1.0;
    if (standIn > 0)
    {
        after = GetEntProp(standIn, Prop_Send, "m_nCurrency");
        g_UpgradeSpeed[2] = GetEntPropFloat(standIn, Prop_Send, "m_flMaxspeed");
    }
    bool ok = g_UpgradeBought > 0 && after == g_UpgradeStart && FloatAbs(g_UpgradeSpeed[2] - g_UpgradeSpeed[0]) < 0.5;
    PrintToServer("[HOSTCHECK] UPGRADES map=%s mission=%s start=%d bought=%d spent=%d speed=%.0f->%.0f->%.0f after=%d ok=%d",
        map, g_UpgradeMission, g_UpgradeStart, g_UpgradeBought, g_UpgradeSpent, g_UpgradeSpeed[0], g_UpgradeSpeed[1], g_UpgradeSpeed[2], after, ok);
    g_UpgradeState = 2;
    // The clock and the last wave next, when asked for (ends.inc).
    if (!StartEnds())
    {
        LeaveMap();
    }
    return Plugin_Stop;
}
