// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// How the payload bar follows a driving Tank, and what AOT's timer costs.
// Included from tests/aot_tank_hit_test.sp.

#define TIMER_CALLS 2000
// Seconds the bar may stand still while the Tank drives.
#define BAR_STILL_MOST 0.35

int g_BarLooks;
int g_BarSteps;
float g_BarFirst = -1.0;
float g_BarLast = -1.0;
float g_BarChangedAt;
float g_BarStill;
float g_BarStep;
float g_BarDrive;
float g_BarAt[3];

// The robots' enabled train watcher, or -1.
int RobotWatcher()
{
    int watcher = -1;
    int found = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (!GetEntProp(watcher, Prop_Data, "m_bDisabled") && (found == -1 || GetEntProp(watcher, Prop_Send, "m_iTeamNum") == RobotSide()))
        {
            found = watcher;
        }
    }
    return found;
}

// How much of the track is done, 0 to 1, or -1 when the map does not say.
float TrackDone()
{
    int watcher = RobotWatcher();
    return watcher != -1 ? GetEntPropFloat(watcher, Prop_Send, "m_flTotalProgress") : -1.0;
}

void LookAtBar(int tank)
{
    int watcher = RobotWatcher();
    if (watcher == -1)
    {
        return;
    }
    float now = GetGameTime();
    float progress = GetEntPropFloat(watcher, Prop_Send, "m_flTotalProgress");
    float origin[3];
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", origin);
    if (g_BarLooks++ == 0)
    {
        g_BarFirst = progress;
        g_BarLast = progress;
        g_BarChangedAt = now;
        g_BarAt = origin;
        return;
    }
    g_BarDrive += GetVectorDistance(origin, g_BarAt);
    g_BarAt = origin;
    float still = now - g_BarChangedAt;
    if (still > g_BarStill)
    {
        g_BarStill = still;
    }
    float step = FloatAbs(progress - g_BarLast);
    if (step > 0.0)
    {
        g_BarSteps++;
        g_BarStep = step > g_BarStep ? step : g_BarStep;
        g_BarLast = progress;
        g_BarChangedAt = now;
    }
}

bool IsBarSmooth()
{
    return g_BarLooks > 1 && g_BarStill <= BAR_STILL_MOST;
}

void EndBar()
{
    PrintToServer("[TANKHIT] BAR looks=%d changes=%d longest_still=%.2fs biggest_step=%.3f%% from=%.2f%% to=%.2f%% tank_drove=%.0f",
        g_BarLooks, g_BarSteps, g_BarStill, g_BarStep * 100.0, g_BarFirst * 100.0, g_BarLast * 100.0, g_BarDrive);
}

// AOT's own timer, called many times with a Tank out.
void TimeBarTimer()
{
    Handle aot = FindPluginByFile("aot.smx");
    Function timer = aot != null ? GetFunctionByName(aot, "Timer_AotTankCart") : INVALID_FUNCTION;
    if (timer == INVALID_FUNCTION)
    {
        PrintToServer("[TANKHIT] COST this AOT has no Timer_AotTankCart");
        return;
    }
    Profiler clock = new Profiler();
    clock.Start();
    for (int call = 0; call < TIMER_CALLS; call++)
    {
        Call_StartFunction(aot, timer);
        Call_PushCell(0);
        Call_Finish();
    }
    clock.Stop();
    PrintToServer("[TANKHIT] COST Timer_AotTankCart calls=%d us_each=%.1f", TIMER_CALLS, clock.Time * 1000000.0 / float(TIMER_CALLS));
    delete clock;
}
