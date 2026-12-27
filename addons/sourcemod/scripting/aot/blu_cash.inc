// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_CASH_INCLUDED
    #endinput
#endif
#define _AOT_BLU_CASH_INCLUDED

// AOT: a BLU human's money in mixed mode. BLU humans earn what RED earns, so
// they can buy upgrades as RED does (blu_upgrades.inc). In Mann vs. Machine
// all of RED's money is one sum: the mission's starting money plus every
// credit RED picked up, less what the player spent
// (CPopulationManager::RestorePlayerCurrency). TF2 gives that sum to a human
// who joins RED, and again to RED at every round start; it never gives it to
// BLU. So:
//   - a human who joins BLU from spectator first joins RED for an instant,
//     unseen, and gets TF2's own sum (GetTeamAssignmentOverride sets it);
//     one who comes from RED keeps the RED money it has;
//   - after that, every credit RED picks up is paid to each BLU human too,
//     read from the mission's stats (tf_mann_vs_machine_stats, the credits
//     TF2 counts as acquired);
//   - a lost wave takes back what RED picked up in it, from BLU humans too,
//     and the round start returns them to BLU with TF2's sum again
//     (teams.inc), which also refunds upgrades the checkpoint undid.
// A BLU human never takes cash packs itself (blu_pickups.inc).
// Included from aot.sp.

// The stats' credits at the last payment; -1 before the first read.
int g_AotPaidCredits = -1;
// Where the three wave stats keep their credits (sendprop offsets).
int g_AotStatsTableOffsets[3] = {-1, ...};
int g_AotCreditsAcquiredOffset = -1;
int g_AotCreditsBonusOffset = -1;

// Adds to a player's money the way TF2 does (CTFPlayer::AddCurrency): never
// below 0, and at most 30,000, unless the server lifted that cap. Every payout
// goes through here: one that wrote the capped sum itself took all the money
// above 30,000 from players on such a server.
void PayAotMoney(int client, int amount)
{
    RunAotScript(client, "self.AddCurrency(%d)", amount);
}

void StartAotBluCash()
{
    g_AotPaidCredits = -1;
}

// The credits RED picked up in the whole mission, bonus credits included:
// MannVsMachineStats_GetAcquiredCredits(-1), the sum TF2 pays RED from.
// The stats keep it in three parts (the waves before the last one, the last
// one, the current one), each with the same fields; -1 when there are no
// stats.
int GetAotAcquiredCredits()
{
    int stats = FindEntityByClassname(-1, "tf_mann_vs_machine_stats");
    if (stats == -1 || !FindAotCreditOffsets())
    {
        return -1;
    }
    int credits;
    for (int table = 0; table < sizeof(g_AotStatsTableOffsets); table++)
    {
        credits += GetEntData(stats, g_AotStatsTableOffsets[table] + g_AotCreditsAcquiredOffset, 4);
        credits += GetEntData(stats, g_AotStatsTableOffsets[table] + g_AotCreditsBonusOffset, 4);
    }
    return credits;
}

bool FindAotCreditOffsets()
{
    if (g_AotCreditsBonusOffset != -1)
    {
        return true;
    }
    static const char tables[][] = {"m_runningTotalWaveStats", "m_previousWaveStats", "m_currentWaveStats"};
    for (int table = 0; table < sizeof(tables); table++)
    {
        g_AotStatsTableOffsets[table] = FindSendPropInfo("CMannVsMachineStats", tables[table]);
        if (g_AotStatsTableOffsets[table] <= 0)
        {
            LogError("AOT: CMannVsMachineStats has no %s; BLU humans get no money from RED's credits", tables[table]);
            return false;
        }
    }
    // The fields' place inside one wave's stats (DT_CMannVsMachineWaveStats).
    int acquired;
    int bonus;
    FindSendPropInfo("CMannVsMachineStats", "nCreditsAcquired", _, _, acquired);
    FindSendPropInfo("CMannVsMachineStats", "nCreditsBonus", _, _, bonus);
    if (acquired < 0 || bonus <= 0)
    {
        LogError("AOT: the MvM stats have no credit fields; BLU humans get no money from RED's credits");
        return false;
    }
    g_AotCreditsAcquiredOffset = acquired;
    g_AotCreditsBonusOffset = bonus;
    return true;
}

// Counts credits as picked up after the last wave was won, where TF2 puts a
// pickup between waves (CPopulationManager::OnCurrencyCollected: the stats'
// previous wave). RED's money at the next round start includes them, and
// SyncAotBluCash pays them to BLU humans. False when there are no stats.
bool AddAotLastWaveCredits(int amount)
{
    int stats = FindEntityByClassname(-1, "tf_mann_vs_machine_stats");
    if (stats == -1 || !FindAotCreditOffsets())
    {
        return false;
    }
    int at = g_AotStatsTableOffsets[1] + g_AotCreditsAcquiredOffset;
    SetEntData(stats, at, GetEntData(stats, at, 4) + amount, 4, true);
    return true;
}

// Pays out the credits RED picked up since the last payment: on the play
// modes' tick, and before a human joins BLU, so the change is paid to the
// BLU humans who were there when RED picked it up, and nobody gets it twice.
void SyncAotBluCash()
{
    int credits = GetAotAcquiredCredits();
    if (credits < 0)
    {
        return;
    }
    int change = g_AotPaidCredits < 0 || !AotModeAllowsBluHumans() ? 0 : credits - g_AotPaidCredits;
    g_AotPaidCredits = credits;
    if (change == 0)
    {
        return;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotBluHuman(client))
        {
            PayAotMoney(client, change);
            AotTrace("blu_cash", "client=%d change=%d currency=%d credits=%d", client, change, GetEntProp(client, Prop_Send, "m_nCurrency"), credits);
        }
    }
}

// TF2's RED money for a human not on RED: a join to RED, with RED's size
// lifted for this one move and its chat line hidden, sets it
// (CTFGameRules::GetTeamAssignmentOverride: acquired credits plus starting
// money, less what the player spent). The caller moves the human on to BLU
// in the same frame, so nobody sees the stop.
void GiveAotRedWallet(int client)
{
    SyncAotBluCash();
    int size = g_CvarAotDefendersSize.IntValue;
    g_CvarAotDefendersSize.SetInt(MaxClients, false, false);
    g_AotQuietTeamChange[client] = true;
    ChangeClientTeam(client, view_as<int>(TFTeam_Red));
    g_AotQuietTeamChange[client] = false;
    g_CvarAotDefendersSize.SetInt(size, false, false);
}
