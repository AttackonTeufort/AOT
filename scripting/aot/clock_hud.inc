// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_CLOCK_HUD_INCLUDED
    #endinput
#endif
#define _AOT_CLOCK_HUD_INCLUDED

// AOT: the wave's clocks as text under the Mann vs. Machine wave panel (#74).
// The clocks themselves are TF2's team_round_timers and they run on the
// server (attack_timer.inc, koth_clock.inc), but the client draws TF2's clock
// panels where Mann vs. Machine draws its wave panel, at the top centre:
//   - the round timer of a payload, control point or CTF map shows in the
//     match status panel, on top of the wave bar, so it covers the wave
//     number on the stock HUD and sits behind the wave panel on others;
//   - the two King of the Hill clocks (CTFHudKothTimeStatus) are drawn
//     behind the wave panel, so nobody sees them at all.
// A server cannot move a client's panels, so AOT writes the same clocks as a
// HUD message right under the wave panel (and under a Tank's health bar),
// which every HUD shows: BLU's clock in BLU's colour and RED's in RED's, on
// the play modes' tick, while a wave runs. A clock at zero while the round
// waits for a contested point or cart says Overtime, as TF2's does.
// aot_clock_hud 0 turns it off.
// Included from aot.sp.

// Under the wave panel and a Tank's bar: they end at about 17% of the height.
#define AOT_CLOCK_HUD_Y 0.19
// With two clocks: BLU's left of the centre, RED's right of it.
#define AOT_CLOCK_HUD_BLU_X 0.435
#define AOT_CLOCK_HUD_RED_X 0.515
// Over two ticks, so a late tick leaves no gap; the next tick writes over it.
#define AOT_CLOCK_HUD_HOLD 1.2

ConVar g_CvarAotClockHud;
Handle g_AotClockHudBlu;
Handle g_AotClockHudRed;
// Something was shown last tick, so it is cleared once when it ends.
bool g_AotClockHudShown;

void InitAotClockHud()
{
    g_CvarAotClockHud = CreateConVar("aot_clock_hud", "1", "Show the wave's clocks (the round timer, or both King of the Hill clocks) as text under the Mann vs. Machine wave panel, which hides TF2's own clocks", _, true, 0.0, true, 1.0);
    g_AotClockHudBlu = CreateHudSynchronizer();
    g_AotClockHudRed = CreateHudSynchronizer();
}

// On the play modes' tick (modes.inc), after the clocks moved.
void TickAotClockHud()
{
    int blu = -1;
    int red = -1;
    if (g_CvarAotClockHud.BoolValue && IsAotWaveRunning() && !g_AotObjectiveReached)
    {
        if (IsAotKothWanted())
        {
            blu = GetAotShownClock(GameRules_GetPropEnt("m_hBlueKothTimer"));
            red = GetAotShownClock(GameRules_GetPropEnt("m_hRedKothTimer"));
        }
        else
        {
            // The attackers' round timer: only BLU's humans have one.
            blu = GetAotShownClock(EntRefToEntIndex(g_AotAttackTimer));
        }
    }
    if (blu == -1 && red == -1)
    {
        ClearAotClockHud();
        return;
    }
    char text[64];
    bool both = blu != -1 && red != -1;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || IsFakeClient(client))
        {
            continue;
        }
        if (blu != -1)
        {
            // TF2's HUD blue and red (TanLight's neighbours in ClientScheme).
            SetHudTextParams(both ? AOT_CLOCK_HUD_BLU_X : -1.0, AOT_CLOCK_HUD_Y, AOT_CLOCK_HUD_HOLD, 153, 204, 255, 255, 0, 0.0, 0.0, 0.0);
            FormatAotClock(client, "BLU", blu, text, sizeof(text));
            ShowSyncHudText(client, g_AotClockHudBlu, "%s", text);
        }
        if (red != -1)
        {
            SetHudTextParams(both ? AOT_CLOCK_HUD_RED_X : -1.0, AOT_CLOCK_HUD_Y, AOT_CLOCK_HUD_HOLD, 255, 110, 100, 255, 0, 0.0, 0.0, 0.0);
            FormatAotClock(client, "RED", red, text, sizeof(text));
            ShowSyncHudText(client, g_AotClockHudRed, "%s", text);
        }
    }
    if (!g_AotClockHudShown)
    {
        AotTrace("aot_clock_hud", "shown=1 blu=%d red=%d", blu, red);
        g_AotClockHudShown = true;
    }
}

void ClearAotClockHud()
{
    if (!g_AotClockHudShown)
    {
        return;
    }
    g_AotClockHudShown = false;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && !IsFakeClient(client))
        {
            ClearSyncHud(client, g_AotClockHudBlu);
            ClearSyncHud(client, g_AotClockHudRed);
        }
    }
    AotTrace("aot_clock_hud", "shown=0");
}

// Whole seconds left on a clock that is on, or -1: none, or switched off
// (BLU's King of the Hill clock while nobody has taken the hill is on and
// paused, so it shows its full time, as TF2's does).
int GetAotShownClock(int clock)
{
    if (clock <= MaxClients || !IsValidEntity(clock))
    {
        return -1;
    }
    if (GetEntProp(clock, Prop_Send, "m_bIsDisabled") && !IsAotKothWanted())
    {
        return -1;
    }
    float left = GetAotClockLeft(clock);
    if (left <= 0.0)
    {
        return 0;
    }
    // TF2's own clock drops the fraction (CTFTimePanel: an int of
    // GetTimeRemaining), 4:37.8 shows 4:37, so both clocks show the same.
    return RoundToFloor(left);
}

// "BLU 3:20", or "BLU Overtime" in the player's language.
void FormatAotClock(int client, const char[] team, int seconds, char[] text, int maxlen)
{
    if (seconds < 0)
    {
        text[0] = '\0';
    }
    else if (seconds == 0)
    {
        char overtime[48];
        AotText(client, overtime, sizeof(overtime), "Overtime");
        FormatEx(text, maxlen, "%s %s", team, overtime);
    }
    else
    {
        FormatEx(text, maxlen, "%s %d:%02d", team, seconds / 60, seconds % 60);
    }
}
