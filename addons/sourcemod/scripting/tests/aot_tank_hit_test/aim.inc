// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The Tank hit test's aim: when a shot may be fired, how it flies, and whether
// the ground is in its way. Included from tests/aot_tank_hit_test.sp.

// Two shots in the air at a time aim at least this far apart, in units: closer
// ones meet each other on the way (an arrow stops a rocket, a pipe and another arrow).
#define SHOTS_APART 12.0
// Seconds after which a shot at the Tank is there.
#define SHOT_THERE 0.35
// A shot that meets the ground this close to its point has reached it.
#define GROUND_NEAR 1.0

// Whether no other shot is on its way close to this one's. The rockets beside
// the Tank wait for all that aim at it.
bool IsWayFree(int kind, int what)
{
    float now = GetGameTime();
    bool aimed = kind == KIND_STOP || kind == KIND_DRIVE;
    for (int row = g_Shots.Length - 1; row >= 0; row--)
    {
        if (now - view_as<float>(g_Shots.Get(row, Shot::firedAt)) > SHOT_THERE)
        {
            return true;
        }
        int other = g_Shots.Get(row, Shot::kind);
        if (g_Shots.Get(row, Shot::other) != -1 || (other != KIND_STOP && other != KIND_DRIVE))
        {
            continue;
        }
        if (!aimed)
        {
            return false;
        }
        int point = g_Shots.Get(row, Shot::what);
        float apart = 0.0;
        for (int axis = 2; axis < 5; axis++)
        {
            float off = view_as<float>(g_Points.Get(point, axis)) - view_as<float>(g_Points.Get(what, axis));
            apart += off * off;
        }
        if (SquareRoot(apart) * g_Tanks[g_Size] < SHOTS_APART)
        {
            return false;
        }
    }
    return true;
}

// The way a shot flies, and how fast. TF2 cuts each axis of a speed off at
// sv_maxvelocity on its own, which turns a faster shot away from its aim. Here
// the whole speed gives way, so that the shot flies where it is aimed.
float FlyIn(const float away[3], float speed, float velocity[3])
{
    float most = FindConVar("sv_maxvelocity").FloatValue;
    for (int axis = 0; axis < 3; axis++)
    {
        float part = FloatAbs(away[axis]);
        if (part * speed > most)
        {
            speed = most / part;
        }
    }
    velocity = away;
    ScaleVector(velocity, -speed);
    return speed;
}

// Whether the map stops a shot before it is at its point. ShotStart looks from
// the point outward, and the ground of many maps lets a trace out from below.
bool IsBehindGround(int tank, const float start[3], const float target[3])
{
    TR_TraceRayFilter(start, target, MASK_SOLID, RayType_EndPoint, Filter_World, tank);
    if (!TR_DidHit())
    {
        return false;
    }
    float end[3];
    TR_GetEndPosition(end);
    return GetVectorDistance(end, target) > GROUND_NEAR;
}
