// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_ZI_CLOCK_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_ZI_CLOCK_INCLUDED

// Zombie Infection (#71, goal_zi.inc): the wave's clock. RED wins a wave by
// lasting the map's infection timer (infection_timer: 200 s on zi_atoll, 160 s
// on zi_woods), counted from the wave's start. The map's own timer is switched
// off like every map timer on AOT maps (map_rules.inc), so AOT counts on game
// time and writes what is left under the Mann vs. Machine wave panel, with
// the humans still on RED. At zero the wave is won as a hill's clock wins it
// (koth_clock.inc): the objective is done, so nothing loses the wave in the
// same moment, and the mission moves on (WinAotAttackWave). Destroying every
// robot first wins it too, by TF2's own wave end. A map without a round timer
// is won by the robots alone.
// Included from goal_zi.inc.

// The map's infection timer, by name; without one the map's round timer.
#define AOT_ZI_TIMER_NAME "infection_timer"
// What won the wave, for blu_attack.inc's log.
#define AOT_ZI_TIMER_WIN "timer"
// Where clock_hud.inc writes, under the wave panel; it has nothing to show on
// this mode with the humans on RED.
#define AOT_ZI_HUD_Y 0.19
// Over two ticks, so a late tick leaves no gap; the next tick writes over it.
#define AOT_ZI_HUD_HOLD 1.2

Handle g_AotZiHud;
// A wave of this mode runs: it began, and has not ended.
bool g_AotZiInWave;
// Game time the running wave's clock reaches zero; 0 without a clock.
float g_AotZiClockEnd;
int g_AotZiClockLength;
// The running wave was won by the clock.
bool g_AotZiTimerWon;

void CreateAotZiHud()
{
    if (g_AotZiHud == null)
    {
        g_AotZiHud = CreateHudSynchronizer();
    }
}

// The length of the map's infection timer in seconds and its name; 0 without one.
int GetAotZiMapSeconds(char[] name, int maxlen)
{
    int found = -1;
    int timer = -1;
    while ((timer = FindEntityByClassname(timer, "team_round_timer")) != -1)
    {
        GetEntPropString(timer, Prop_Data, "m_iName", name, maxlen);
        if (StrEqual(name, AOT_ZI_TIMER_NAME, false))
        {
            found = timer;
            break;
        }
    }
    if (found == -1)
    {
        found = FindAotMapRoundTimer();
    }
    if (found == -1)
    {
        name[0] = '\0';
        return 0;
    }
    GetEntPropString(found, Prop_Data, "m_iName", name, maxlen);
    return GetEntProp(found, Prop_Send, "m_nTimerInitialLength");
}

// Seconds left on the running wave's clock; -1 without one.
int GetAotZiClockLeft()
{
    if (g_AotZiClockEnd <= 0.0)
    {
        return -1;
    }
    float left = g_AotZiClockEnd - GetGameTime();
    return left > 0.0 ? RoundToCeil(left) : 0;
}

// A wave begins: its clock starts at the map's length.
void StartAotZiClock()
{
    char name[64];
    int seconds = GetAotZiMapSeconds(name, sizeof(name));
    g_AotZiInWave = true;
    g_AotZiTimerWon = false;
    g_AotZiClockLength = seconds;
    g_AotZiClockEnd = seconds > 0 ? GetGameTime() + float(seconds) : 0.0;
    int humans = CountAotHumans(view_as<int>(TFTeam_Red));
    AotTrace("aot_zi_clock", "wave=%d seconds=%d timer=%s humans=%d", GetAotWave(), seconds, name, humans);
    if (seconds <= 0)
    {
        LogMessage("AOT: Zombie Infection wave %d on %s: the map has no infection timer, so RED wins by destroying every robot; a human killed joins the robots",
            GetAotWave(), g_AotMap);
        AotChatAll("Zombie Infection: destroy every robot.");
        AotChatAll("Whoever dies joins the robots, melee only.");
        return;
    }
    LogMessage("AOT: Zombie Infection wave %d on %s: RED wins by surviving %d s (\"%s\") or destroying every robot; a human killed joins the robots",
        GetAotWave(), g_AotMap, seconds, name);
    char time[16];
    FormatEx(time, sizeof(time), "%d:%02d", seconds / 60, seconds % 60);
    AotChatAll("Zombie Infection: survive for %s, or destroy every robot.", time);
    AotChatAll("Whoever dies joins the robots, melee only.");
}

// On the tick in a wave: the clock on everybody's screen, and the win at zero.
void TickAotZiClock(int humans)
{
    if (!g_AotZiInWave || g_AotObjectiveReached)
    {
        return;
    }
    ShowAotZiHud(GetAotZiClockLeft(), humans);
    if (g_AotZiClockEnd <= 0.0 || GetGameTime() < g_AotZiClockEnd)
    {
        return;
    }
    g_AotZiClockEnd = 0.0;
    g_AotZiTimerWon = true;
    g_AotObjectiveReached = true;
    LogMessage("AOT: RED survived the infection for %d s in wave %d on %s with %d human%s left; RED wins the wave", g_AotZiClockLength,
        GetAotWave(), g_AotMap, humans, humans == 1 ? "" : "s");
    AotTrace("aot_zi_won", "by=timer wave=%d seconds=%d red=%d infected=%d", GetAotWave(), g_AotZiClockLength, humans, CountAotZiInfected(false));
    AotChatAll("Time is up: RED survived the infection!");
    WinAotAttackWave(AOT_ZI_TIMER_WIN);
}

void ShowAotZiHud(int left, int humans)
{
    char time[16];
    char goal[64];
    char count[64];
    FormatEx(time, sizeof(time), "%d:%02d", left / 60, left % 60);
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && !IsFakeClient(client))
        {
            goal[0] = '\0';
            if (left >= 0)
            {
                AotText(client, goal, sizeof(goal), "Survive: %s", time);
            }
            AotText(client, count, sizeof(count), "Humans left: %d", humans);
            // TF2's HUD red (clock_hud.inc).
            SetHudTextParams(-1.0, AOT_ZI_HUD_Y, AOT_ZI_HUD_HOLD, 255, 110, 100, 255, 0, 0.0, 0.0, 0.0);
            ShowSyncHudText(client, g_AotZiHud, "%s%s%s", goal, goal[0] == '\0' ? "" : AOT_GAP, count);
        }
    }
}

// The wave ended (event): a won wave the clock did not win was won by
// destroying every robot.
void EndAotZiClock(const char[] eventName, int infections)
{
    bool won = StrEqual(eventName, "mvm_wave_complete") || StrEqual(eventName, "mvm_mission_complete");
    if (g_AotZiInWave && won && !g_AotZiTimerWon)
    {
        int left = GetAotZiClockLeft();
        LogMessage("AOT: RED destroyed every robot in wave %d on %s (%d human%s infected, %d s left on the clock)", GetAotWave(), g_AotMap,
            infections, infections == 1 ? "" : "s", left);
        AotTrace("aot_zi_won", "by=robots wave=%d left=%d infected=%d", GetAotWave(), left, infections);
    }
    if (g_AotZiInWave)
    {
        AotTrace("aot_zi_end", "event=%s wave=%d by=%s infections=%d", eventName, GetAotWave(),
            g_AotZiTimerWon ? AOT_ZI_TIMER_WIN : (won ? "robots" : "lost"), infections);
    }
    g_AotZiInWave = false;
    g_AotZiClockEnd = 0.0;
}

void ResetAotZiClock()
{
    g_AotZiInWave = false;
    g_AotZiClockEnd = 0.0;
    g_AotZiClockLength = 0;
    g_AotZiTimerWon = false;
}
