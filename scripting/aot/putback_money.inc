// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_PUTBACK_MONEY_INCLUDED
    #endinput
#endif
#define _AOT_PUTBACK_MONEY_INCLUDED

// AOT: the humans' money when a map is put back (putback.inc). At every round
// start TF2 sets each RED player's money to the mission's starting money plus
// the credits RED acquired, less what the player spent
// (CPopulationManager::RestorePlayerCurrency), and a lost wave's restore pays
// that same sum. A put back has no round start, so AOT pays it itself:
//   - a moment after a round start, or after a human joins a team, the money
//     less the acquired credits is the starting money less what was spent;
//   - a purchase or a refund at an upgrade station (a command with keys,
//     "MVM_Upgrade" or "MVM_Respec") moves it by what it cost;
//   - at the put back each human gets that plus the credits acquired by then.
// A put back only adds money; it never takes any.
// Included from aot.sp after blu_cash.inc.

#define AOT_WALLET_UNKNOWN -1000000
#define AOT_WALLET_READ_DELAY 0.2

// Starting money less spent, per player; AOT_WALLET_UNKNOWN when not read.
int g_AotWalletBase[MAXPLAYERS + 1] = {AOT_WALLET_UNKNOWN, ...};
int g_AotWalletBefore[MAXPLAYERS + 1];

void InitAotWallets()
{
    HookEvent("teamplay_round_start", OnAotWalletRoundStart, EventHookMode_PostNoCopy);
    HookEvent("player_team", OnAotWalletTeam);
}

void ForgetAotWallet(int client)
{
    g_AotWalletBase[client] = AOT_WALLET_UNKNOWN;
}

public void OnAotWalletRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    for (int client = 1; client <= MaxClients; client++)
    {
        ForgetAotWallet(client);
    }
    CreateTimer(AOT_WALLET_READ_DELAY, Timer_AotReadWallets, 0, TIMER_FLAG_NO_MAPCHANGE);
}

public void OnAotWalletTeam(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (client > 0)
    {
        ForgetAotWallet(client);
        CreateTimer(AOT_WALLET_READ_DELAY, Timer_AotReadWallets, event.GetInt("userid"), TIMER_FLAG_NO_MAPCHANGE);
    }
}

// Whom a round start pays: everybody on RED (TF2 pays bots too), and BLU's
// humans (teams.inc).
bool IsAotWalletHuman(int client)
{
    if (!IsAotClient(client) || IsClientSourceTV(client) || IsClientReplay(client))
    {
        return false;
    }
    int team = GetClientTeam(client);
    return team == view_as<int>(TFTeam_Red) || (team == view_as<int>(TFTeam_Blue) && IsAotHuman(client));
}

// userid: one player; 0: everybody.
public Action Timer_AotReadWallets(Handle timer, any userid)
{
    SyncAotBluCash();
    int credits = GetAotAcquiredCredits();
    for (int client = 1; client <= MaxClients && credits >= 0; client++)
    {
        if (IsAotWalletHuman(client) && (userid == 0 || GetClientUserId(client) == userid))
        {
            g_AotWalletBase[client] = GetEntProp(client, Prop_Send, "m_nCurrency") - credits;
        }
    }
    return Plugin_Continue;
}

public Action OnClientCommandKeyValues(int client, KeyValues kv)
{
    if (IsAotClient(client))
    {
        g_AotWalletBefore[client] = GetEntProp(client, Prop_Send, "m_nCurrency");
    }
    return Plugin_Continue;
}

public void OnClientCommandKeyValues_Post(int client, KeyValues kv)
{
    if (IsAotClient(client) && g_AotWalletBase[client] != AOT_WALLET_UNKNOWN)
    {
        g_AotWalletBase[client] += GetEntProp(client, Prop_Send, "m_nCurrency") - g_AotWalletBefore[client];
    }
}

// What a round start would pay: each human's missing money. The count of
// humans paid.
int PutAotMoneyBack()
{
    SyncAotBluCash();
    int credits = GetAotAcquiredCredits();
    int paid;
    for (int client = 1; client <= MaxClients && credits >= 0; client++)
    {
        if (!IsAotWalletHuman(client) || g_AotWalletBase[client] == AOT_WALLET_UNKNOWN)
        {
            continue;
        }
        int money = GetEntProp(client, Prop_Send, "m_nCurrency");
        int due = g_AotWalletBase[client] + credits;
        due = due > AOT_MAX_CURRENCY ? AOT_MAX_CURRENCY : due;
        if (due > money)
        {
            SetEntProp(client, Prop_Send, "m_nCurrency", due);
            paid++;
        }
        AotTrace("aot_putback_money", "client=%d money=%d due=%d credits=%d", client, money, due, credits);
    }
    return paid;
}
