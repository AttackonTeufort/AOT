// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_NAV_REFRESH_INCLUDED
    #endinput
#endif
#define _AOT_NAV_REFRESH_INCLUDED

// AOT: TF2 looks at the doors of the map again, so robots walk through a gate
// that opened.
// TF2 marks the nav areas under a closed door as blocked, and robots find no
// way through them. It looks at the doors when a round starts, two seconds
// after the first bot joins, and two seconds after one of its own events: the
// setup ended, or a point was captured or unlocked. A gate that AOT opens
// (setup_gates.inc) sends none of these, so on a server that already had bots
// the robots stood behind an open gate until AOT moved them.
// A map in rounds opens its walls as the round starts (tc_hydro's func_brushes),
// and TF2 looks before they are open: from the second round on the robots found
// no way to the point. So a walk that ends without the goal (robot_reach.inc)
// makes TF2 look again too, once in each wave.
// Included from aot.sp.

// Robots that stand still in their spawn room make TF2 look at the doors again
// (stuck.inc): not more often than this, and only a few times in each wave.
#define AOT_NAV_LOOK_GAP 10.0
#define AOT_NAV_LOOKS 3
float g_NextAotNavLook;
int g_AotNavLooks;
// This wave's look for a walk that did not reach the goal.
bool g_AotNavWayLooked;
// The event that goes out now is AOT's own, and no point unlocked.
bool g_AotNavRefreshing;

// TF2 reads the doors and gates of the map again, two seconds after the event.
// Only the server sees it: players get no announcement.
void RefreshAotNav(const char[] name, const char[] why)
{
    Event event = CreateEvent(name, true);
    if (event == null)
    {
        return;
    }
    g_AotNavRefreshing = true;
    event.Fire(true);
    g_AotNavRefreshing = false;
    g_NextAotNavLook = GetGameTime() + AOT_NAV_LOOK_GAP;
    AotTrace("aot_nav_refresh", "why=%s event=%s", why, name);
}

// For AOT's own hooks of these events (goal_arena.inc).
bool IsAotNavRefreshing()
{
    return g_AotNavRefreshing;
}

// A gate that opened later, or by something else than a setup timer.
void LookAotNavAgain()
{
    float now = GetGameTime();
    // Game time starts again with every map.
    if (g_AotNavLooks >= AOT_NAV_LOOKS || (now < g_NextAotNavLook && g_NextAotNavLook - now <= AOT_NAV_LOOK_GAP))
    {
        return;
    }
    g_AotNavLooks++;
    RefreshAotNav("teamplay_point_unlocked", "robots_stand");
    // And AOT at the way from where they stand (robot_reach.inc).
    g_NextAotReachAt = 0.0;
}

// The robots' walk ended without their goal. The next walk to a marker that was
// moved is 5 seconds later (robot_reach.inc): TF2 has looked by then.
void LookAotNavForWay()
{
    float now = GetGameTime();
    // TF2 looks in a moment anyway: the next walk asks again.
    if (g_AotNavWayLooked || (now < g_NextAotNavLook && g_NextAotNavLook - now <= AOT_NAV_LOOK_GAP))
    {
        return;
    }
    g_AotNavWayLooked = true;
    RefreshAotNav("teamplay_point_unlocked", "no_way");
}

// No wave runs: the next one has all its looks again.
void ForgetAotNavLooks()
{
    g_AotNavLooks = 0;
    g_AotNavWayLooked = false;
}
