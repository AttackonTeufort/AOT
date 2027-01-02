// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_HUD_INCLUDED
    #endinput
#endif
#define _AOT_BLU_HUD_INCLUDED

// AOT: a BLU human's money on screen. TF2's credits panel is drawn by the
// client, and in Mann vs. Machine it draws only for a player on RED
// (CCurrencyStatusPanel::ShouldDraw: the local player's team must be
// TF_TEAM_PVE_DEFENDERS). A server cannot change that rule, so a BLU human,
// who has money (blu_cash.inc) and buys upgrades (blu_upgrades.inc), saw it
// only at the upgrade station. AOT shows it instead as a HUD message where
// TF2's panel sits, at the bottom left (CurrencyStatusPanel in
// scripts/hudlayout.res), on the play modes' tick. As TF2's panel does, it
// stays up while the player is dead and hides on the freeze cam and before
// a class is picked. aot_blu_cash_hud 0 turns it off.
// Included from aot.sp.

// Where TF2's panel shows the money: its box spans about 3% to 10% of the
// width on a 16:9 screen and 94% to 98% of the height.
#define AOT_BLU_HUD_X 0.035
#define AOT_BLU_HUD_Y 0.935
// Over two ticks, so a late tick leaves no gap; the next tick writes over it.
#define AOT_BLU_HUD_HOLD 1.2
// TF2's observer mode on the freeze cam (OBS_MODE_FREEZECAM).
#define AOT_OBS_MODE_FREEZECAM 2

ConVar g_CvarAotBluCashHud;
Handle g_AotBluCashHud;
// The money last shown to each client; -1 when nothing is shown.
int g_AotBluCashShown[MAXPLAYERS + 1] = {-1, ...};

void InitAotBluHud()
{
    g_CvarAotBluCashHud = CreateConVar("aot_blu_cash_hud", "1", "Show BLU humans their money at the bottom left, where TF2 shows RED's (TF2 draws its own panel for RED only)", _, true, 0.0, true, 1.0);
    g_AotBluCashHud = CreateHudSynchronizer();
}

void ForgetAotBluHudClient(int client)
{
    g_AotBluCashShown[client] = -1;
}

bool ShouldShowAotBluCash(int client)
{
    return IsAotBluHuman(client)
        && TF2_GetPlayerClass(client) != TFClass_Unknown
        && GetEntProp(client, Prop_Send, "m_iObserverMode") != AOT_OBS_MODE_FREEZECAM;
}

// On the play modes' tick (modes.inc), after the money is paid out.
void TickAotBluHud()
{
    bool on = g_CvarAotBluCashHud.BoolValue;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!on || !ShouldShowAotBluCash(client))
        {
            if (g_AotBluCashShown[client] != -1)
            {
                if (IsAotClient(client))
                {
                    ClearSyncHud(client, g_AotBluCashHud);
                }
                g_AotBluCashShown[client] = -1;
                AotTrace("blu_cash_hud", "client=%d shown=0", client);
            }
            continue;
        }
        int currency = GetEntProp(client, Prop_Send, "m_nCurrency");
        // CreditsGreen of TF2's scheme (94 150 49), lighter: it has no box
        // behind it here.
        SetHudTextParams(AOT_BLU_HUD_X, AOT_BLU_HUD_Y, AOT_BLU_HUD_HOLD, 148, 214, 92, 255, 0, 0.0, 0.0, 0.0);
        ShowSyncHudText(client, g_AotBluCashHud, "$%d", currency);
        if (currency != g_AotBluCashShown[client])
        {
            AotTrace("blu_cash_hud", "client=%d shown=1 currency=%d", client, currency);
            g_AotBluCashShown[client] = currency;
        }
    }
}
