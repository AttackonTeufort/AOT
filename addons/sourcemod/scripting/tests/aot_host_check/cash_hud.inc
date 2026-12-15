// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// AOT writes a BLU human's money on screen, since TF2 draws its credits panel
// for RED only (AOT's blu_hud.inc), and writes nothing for a RED human, who
// has TF2's panel. Read from AOT's "blu_cash_hud" traces for the stand-in,
// printed after the watch:
//   [HOSTCHECK] CASHHUD map=<map> side=<2 RED, 3 BLU>
//               changes=<amounts AOT showed the stand-in>
//               hud=<the last amount shown, -1 for none>
//               currency=<the stand-in's money now>
//               ok=<1: on BLU an amount was shown and it is the money now;
//                  on RED nothing was shown>

int g_CashHudChanges;
int g_CashHudLast = -1;

void ResetCashHud()
{
    g_CashHudChanges = 0;
    g_CashHudLast = -1;
}

void CashHudSawTrace(const char[] kind, const char[] detail, int standIn)
{
    if (standIn <= 0 || !StrEqual(kind, "blu_cash_hud"))
    {
        return;
    }
    char prefix[64];
    Format(prefix, sizeof(prefix), "client=%d shown=1 currency=", standIn);
    if (StrContains(detail, prefix) == 0)
    {
        g_CashHudChanges++;
        g_CashHudLast = StringToInt(detail[strlen(prefix)]);
    }
}

void PrintCashHud(const char[] map, int standIn, int side)
{
    int currency = standIn > 0 && IsClientInGame(standIn) ? GetEntProp(standIn, Prop_Send, "m_nCurrency") : -1;
    bool ok = side == view_as<int>(TFTeam_Blue)
        ? g_CashHudChanges > 0 && g_CashHudLast == currency
        : g_CashHudChanges == 0;
    PrintToServer("[HOSTCHECK] CASHHUD map=%s side=%d changes=%d hud=%d currency=%d ok=%d",
        map, side, g_CashHudChanges, g_CashHudLast, currency, ok);
}
