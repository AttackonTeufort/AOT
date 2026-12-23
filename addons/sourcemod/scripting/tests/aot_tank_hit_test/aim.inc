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
// How far a shot may start from its point when a wall is close behind it, how
// much room it keeps around its body there, and how much higher than its point
// it may fly over uneven ground.
#define ROOM_TIGHT 25.0
#define ROOM_AROUND 1.0
#define RAISE_MOST 8.0
// A bullet at the very edge of a hit box may pass it: it is tried this much
// further up, down and to the sides too, in units.
#define EDGE 2.0
// A pipe goes off where a line from 32 units behind it to 32 ahead ends: with a
// wall that close behind it the blast is at that wall, away from the Tank. That
// is TF2's own rule, and no player stands so close to a wall that it happens to
// their pipe. So a pipe starts with this much room behind it.
#define PIPE_BACK 36.0
#define PIPE_LOOKS_BACK 32.0
// How far a pipe's box for touches reaches: it goes off on the Tank this close.
#define PIPE_TOUCH 2.0

// Whether no other shot is on its way close to this one's. The rockets beside
// the Tank wait for all that aim at it. A second try flies alone: two arrows
// that met each other must not meet again.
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
        if (!aimed || (g_SecondTry && kind == KIND_STOP))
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
// The shot has a body: a pipe that scrapes over the ground does not go off on
// the Tank any more.
bool IsBehindGround(int tank, const float start[3], const float target[3], float body)
{
    float mins[3];
    float maxs[3];
    for (int axis = 0; axis < 3; axis++)
    {
        mins[axis] = -body;
        maxs[axis] = body;
    }
    TR_TraceHullFilter(start, target, mins, maxs, MASK_SOLID, Filter_World, tank);
    if (TR_StartSolid())
    {
        return true;
    }
    if (!TR_DidHit())
    {
        return false;
    }
    float end[3];
    TR_GetEndPosition(end);
    // A pipe flies 18 units in one tick, and TF2 tells it of the ground it met in
    // that tick before it tells it of the Tank: it only bounces then. So its way is
    // free up to its point, or it starts higher (pl_badwater, the foot of the left side).
    return body > PIPE_TOUCH || GetVectorDistance(end, target) > GROUND_NEAR + body;
}

// Whether a shot that starts here starts in a wall. TF2 lets it fly for one
// tick and then has it go off on the wall it came out of. fall is how much
// higher than here it starts.
bool IsStuck(int tank, const float start[3], float body, float fall)
{
    float mins[3];
    float maxs[3];
    for (int axis = 0; axis < 3; axis++)
    {
        mins[axis] = -body - ROOM_AROUND;
        maxs[axis] = body + ROOM_AROUND;
    }
    maxs[2] += fall;
    TR_TraceHullFilter(start, start, mins, maxs, MASK_SOLID, Filter_World, tank);
    return TR_StartSolid() || TR_DidHit();
}

bool IsInWall(int tank, const float place[3])
{
    float end[3];
    end = place;
    end[2] -= FLOOR_DEEP;
    TR_TraceRayFilter(place, end, MASK_SOLID, RayType_EndPoint, Filter_World, tank);
    return TR_StartSolid() || !TR_DidHit();
}

// Whether the map is this close behind a place on a shot's way.
bool IsWallBehind(int tank, const float place[3], const float away[3], float back)
{
    float end[3];
    for (int axis = 0; axis < 3; axis++)
    {
        end[axis] = place[axis] + away[axis] * back;
    }
    TR_TraceRayFilter(place, end, MASK_SOLID, RayType_EndPoint, Filter_World, tank);
    return TR_StartSolid() || TR_DidHit();
}

// What a pipe that touches something met before, and what is behind it there.
void LookAtPipe(int entity, int tank, const float place[3], Shot shot)
{
    float away[3];
    SubtractVectors(shot.start, shot.target, away);
    NormalizeVector(away, away);
    shot.bounced = GetEntProp(entity, Prop_Send, "m_bTouched") != 0;
    shot.walled = IsWallBehind(tank, place, away, PIPE_LOOKS_BACK);
}

// Moves a shot's start out of the wall behind it (a pipe's PIPE_BACK further), and with
// raise the whole way up over uneven ground. False when the shot does not fit
// through there.
bool FindWay(int tank, float start[3], float target[3], const float away[3], float body, float fall, bool raise, bool pipe = false)
{
    while (IsStuck(tank, start, body, fall) || (pipe && IsWallBehind(tank, start, away, PIPE_BACK)))
    {
        for (int axis = 0; axis < 3; axis++)
        {
            start[axis] -= away[axis] * 4.0;
        }
        if (GetVectorDistance(start, target) < ROOM_TIGHT)
        {
            return false;
        }
    }
    for (float up = 0.0; up <= RAISE_MOST; up += 2.0)
    {
        if (!IsBehindGround(tank, start, target, body))
        {
            return true;
        }
        if (!raise)
        {
            return false;
        }
        start[2] += 2.0;
        target[2] += 2.0;
    }
    return false;
}

// A bullet's trace at a point, on past it by further units. The map stops it
// whatever the filter says, so it flies over the ground as the other shots do.
void TraceBullet(int tank, int index, int side, const float start[3], const float target[3], const float away[3], float further)
{
    float from[3];
    float at[3];
    from = start;
    at = target;
    if (!FindWay(tank, from, at, away, 0.0, 0.0, side != SIDE_TOP))
    {
        g_BehindGround++;
        return;
    }
    float end[3];
    for (int axis = 0; axis < 3; axis++)
    {
        end[axis] = at[axis] - away[axis] * further;
    }
    TR_TraceRayFilter(from, end, MASK_SHOT, RayType_EndPoint, Filter_Tank, tank);
    int met = TR_DidHit() ? TR_GetEntityIndex() : -1;
    CountTrace(index, side, WEAPON_BULLET, met == tank || BulletBeside(tank, from, end), GetVectorDistance(from, at), from, met);
}

// Whether a bullet that passed the Tank hits it a little beside its way. The
// trace that hit, or the last one, is the one to read afterwards.
bool BulletBeside(int tank, const float start[3], const float end[3])
{
    for (int look = 0; look < 6; look++)
    {
        float from[3];
        float to[3];
        from = start;
        to = end;
        float off = look % 2 == 0 ? EDGE : -EDGE;
        from[2 - look / 2] += off;
        to[2 - look / 2] += off;
        TR_TraceRayFilter(from, to, MASK_SHOT, RayType_EndPoint, Filter_Tank, tank);
        if (TR_GetEntityIndex() == tank)
        {
            return true;
        }
    }
    return false;
}
