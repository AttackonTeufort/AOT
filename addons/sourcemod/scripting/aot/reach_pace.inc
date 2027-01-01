// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_REACH_PACE_INCLUDED
    #endinput
#endif
#define _AOT_REACH_PACE_INCLUDED

// AOT: how much of the robots' way search (robot_reach.inc) goes into one frame.
// The cost of an area differs by map and by server, so a fixed count took over
// a millisecond in 160 frames of a minute (#204). Each frame's time sets the
// count for the next one. The search looks at the areas in the same order,
// however many go into a frame. Only what has no game in it is here, for the
// unit test (tests/aot_reach_test.sp).

// The seconds one frame of the search is meant to take.
#define AOT_REACH_TIME 0.0004
// The units of work in the first frame, and the least and the most of any. An
// area whose links are known is one unit, one that is read first is
// AOT_REACH_READ.
#define AOT_REACH_AREAS 30
#define AOT_REACH_AREAS_MIN 8
#define AOT_REACH_AREAS_MAX 60
#define AOT_REACH_READ 4
// One slow frame takes the count down at once; it comes back in steps.
#define AOT_REACH_AREAS_UP 4

// The units for the next frame, after one of this many took this many seconds.
int GetAotReachPace(int areas, float took)
{
    int next = areas + AOT_REACH_AREAS_UP;
    if (took > 0.0)
    {
        float fit = float(areas) * AOT_REACH_TIME / took;
        next = fit < float(next) ? RoundToFloor(fit) : next;
    }
    if (next < AOT_REACH_AREAS_MIN)
    {
        return AOT_REACH_AREAS_MIN;
    }
    return next > AOT_REACH_AREAS_MAX ? AOT_REACH_AREAS_MAX : next;
}
