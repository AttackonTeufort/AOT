// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The Tank hit test's shots: planned as rows of g_Plan, fired a few each tick,
// watched until they touch something, counted at the end of a stop (count.inc).
// Included from tests/aot_tank_hit_test.sp.

#define SHOTS_A_TICK 24
// Points a volley at the driving Tank takes of those a stop takes: one in this many.
#define VOLLEY_SHARE 12
// How far behind the seen surface a trace still looks for the Tank, at TF2's own size.
#define TRACE_ON 60.0
#define ROOM_LEAST 40.0
// A bullet at the very edge of a hit box may pass it: it is tried this much
// further up, down and to the sides too, in units.
#define EDGE 2.0
#define FLOOR_DEEP 400.0

enum
{
    WEAPON_BULLET,
    WEAPON_BOX,
    WEAPON_ROCKET,
    WEAPON_DIRECT,
    WEAPON_FAST,
    WEAPON_PIPE,
    WEAPON_ARROW,
    WEAPONS
}

enum
{
    KIND_STOP,
    KIND_DRIVE,
    KIND_FLOOR,
    KIND_PAST
}

enum
{
    LAUNCHER_ROCKET,
    LAUNCHER_DIRECT,
    LAUNCHER_X1000,
    LAUNCHERS
}

#define DISTANCES 8
#define PASTS 2

char g_WeaponNames[WEAPONS][] = { "bullet", "box", "rocket", "direct", "direct_x2.6", "pipe", "arrow" };
char g_LauncherNames[LAUNCHERS][] = { "rocket", "direct", "direct_x1000" };
float g_Speeds[WEAPONS] = { 0.0, 0.0, 1100.0, 1980.0, 5148.0, 1200.0, 2600.0 };
float g_Reach[WEAPONS] = { 250.0, 250.0, 250.0, 250.0, 250.0, 90.0, 200.0 };
// How far a weapon's projectile reaches around its middle however it is turned
// (a rocket is a point, and stays off the ground by this much),
// and the share of the map's gravity that pulls it down.
float g_Bodies[WEAPONS] = { 0.0, 0.0, 0.5, 0.5, 0.5, 5.0, 1.8 };
float g_Falls[WEAPONS] = { 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.1 };
float g_Distances[DISTANCES] = { 1.0, 3.0, 6.0, 12.0, 25.0, 50.0, 100.0, 140.0 };
float g_Pasts[PASTS] = { 6.0, 20.0 };

enum struct Shot
{
    int ref;
    int kind;
    // A WEAPON_, or for KIND_FLOOR and KIND_PAST a LAUNCHER_.
    int weapon;
    int side;
    // A row of g_Points, or a row of g_Distances or g_Pasts.
    int what;
    bool touched;
    float hurt;
    int blows;
    // The entity it went off on, -1 before it did, and where.
    int other;
    float seenGap;
    float boxGap;
    // When and from where to where it was fired, and how far it came.
    float firedAt;
    float start[3];
    float target[3];
    float flew;
    // The last thing it touched that is not solid.
    int passed;
}

ArrayList g_Shots;
// [kind, weapon, side, what], fired from the end.
ArrayList g_Plan;
// Shots at a stopped Tank that it did not take, as rows of g_Plan: now and then
// one meets another shot or a robot. Each is fired once more, and counts then.
ArrayList g_Again;
bool g_SecondTry;
int g_AgainAll;
int g_Launchers[LAUNCHERS] = { INVALID_ENT_REFERENCE, ... };
int g_RocketDamage;
int g_StrayBlows;
// Shots not fired: the ground or a wall is in front of the point, so nobody sees it from there.
int g_BehindGround;
// Traces at the box exactly along the Tank's axes: how many, and how many hit.
// They do not count for the result (AimOut).
int g_Straight[2];

// [drive or not][size][side][weapon]
int g_Fired[2][SIZES][SIDES][WEAPONS];
int g_Hits[2][SIZES][SIDES][WEAPONS];
int g_Covered[SIZES][SIDES];
// How far before the seen surface the box stops a shot: the most, the sum, and
// the furthest behind the surface it did.
float g_EarlyMost[SIZES][SIDES][2];
float g_EarlySum[SIZES][SIDES][2];
float g_LateMost[SIZES][SIDES][2];
// [size][launcher][distance]: fired, touched the Tank, hurt it; damage and gaps.
int g_Floor[SIZES][LAUNCHERS][DISTANCES][3];
float g_FloorSum[SIZES][LAUNCHERS][DISTANCES][3];
int g_Past[SIZES][LAUNCHERS][PASTS][3];
float g_PastSum[SIZES][LAUNCHERS][PASTS][3];

void InitShots()
{
    g_Shots = new ArrayList(sizeof(Shot));
    g_Plan = new ArrayList(4);
    g_Again = new ArrayList(4);
    // The damage is the field after m_iDeflected.
    g_RocketDamage = FindSendPropInfo("CTFProjectile_Rocket", "m_iDeflected") + 4;
}

void Plan(int kind, int weapon, int side, int what)
{
    int row = g_Plan.Push(kind);
    g_Plan.Set(row, weapon, 1);
    g_Plan.Set(row, side, 2);
    g_Plan.Set(row, what, 3);
}

// Every point with one projectile, another one at the next stop; then the
// rockets beside and past the Tank.
void PlanStop()
{
    g_Plan.Clear();
    g_Again.Clear();
    g_SecondTry = false;
    for (int launcher = 0; launcher < LAUNCHERS; launcher++)
    {
        for (int side = 0; side < SIDE_TOP; side++)
        {
            for (int row = 0; row < DISTANCES; row++)
            {
                Plan(KIND_FLOOR, launcher, side, row);
            }
            for (int row = 0; row < PASTS; row++)
            {
                Plan(KIND_PAST, launcher, side, row);
            }
        }
    }
    for (int index = 0; index < g_Points.Length; index++)
    {
        Plan(KIND_STOP, WEAPON_ROCKET + (index + g_Stop) % (WEAPONS - WEAPON_ROCKET), g_Points.Get(index, 0), index);
    }
}

// The stop's missed shots once more. False when there are none or they had their second try.
bool PlanAgain()
{
    if (g_SecondTry || g_Again.Length == 0)
    {
        return false;
    }
    g_SecondTry = true;
    for (int row = 0; row < g_Again.Length; row++)
    {
        Plan(g_Again.Get(row, 0), g_Again.Get(row, 1), g_Again.Get(row, 2), g_Again.Get(row, 3));
    }
    g_AgainAll += g_Again.Length;
    g_Again.Clear();
    return true;
}

void PlanVolley()
{
    for (int index = (g_AllStops * 5) % VOLLEY_SHARE; index < g_Points.Length; index += VOLLEY_SHARE)
    {
        Plan(KIND_DRIVE, WEAPON_ROCKET + (index / VOLLEY_SHARE + g_Stop) % (WEAPONS - WEAPON_ROCKET), g_Points.Get(index, 0), index);
    }
}

// False when nothing is left to fire.
bool FireNext(int tank, int standIn)
{
    if (g_Plan.Length == 0)
    {
        return false;
    }
    int shots = 0;
    for (int row = g_Plan.Length - 1; row >= 0 && shots < SHOTS_A_TICK; row--)
    {
        int kind = g_Plan.Get(row, 0);
        int weapon = g_Plan.Get(row, 1);
        int side = g_Plan.Get(row, 2);
        int what = g_Plan.Get(row, 3);
        if (!IsWayFree(kind, what))
        {
            continue;
        }
        g_Plan.Erase(row);
        shots++;
        if (kind == KIND_FLOOR || kind == KIND_PAST)
        {
            FireBeside(tank, standIn, kind, weapon, side, what);
        }
        else
        {
            FireAt(tank, standIn, kind, weapon, side, what);
        }
    }
    return true;
}

public bool Filter_World(int entity, int mask, any tank)
{
    if (entity == 0)
    {
        return true;
    }
    if (entity <= MaxClients || entity == tank || !IsValidEntity(entity))
    {
        return false;
    }
    char class[32];
    GetEntityClassname(entity, class, sizeof(class));
    return strncmp(class, "tf_projectile", 13) != 0 && (!HasEntProp(entity, Prop_Send, "moveparent") || GetEntPropEnt(entity, Prop_Send, "moveparent") != tank);
}

public bool Filter_Tank(int entity, int mask, any tank)
{
    return entity == tank;
}

// Where a shot at a point starts: straight out from its side, before the next
// wall. False when the map covers the point.
bool ShotStart(int tank, const float target[3], const float away[3], float reach, float start[3], float &room)
{
    float end[3];
    end = away;
    ScaleVector(end, reach);
    AddVectors(target, end, end);
    TR_TraceRayFilter(target, end, MASK_SOLID, RayType_EndPoint, Filter_World, tank);
    if (TR_StartSolid())
    {
        return false;
    }
    TR_GetEndPosition(end);
    room = GetVectorDistance(target, end) - 4.0;
    start = away;
    ScaleVector(start, room);
    AddVectors(target, start, start);
    return room >= ROOM_LEAST;
}

// At a stop: the bullet's trace and the box's, at every point.
void TraceAll(int tank)
{
    float scale = GetEntPropFloat(tank, Prop_Send, "m_flModelScale");
    for (int index = 0; index < g_Points.Length; index++)
    {
        int side = g_Points.Get(index, 0);
        float target[3];
        float away[3];
        float start[3];
        float room;
        PointInWorld(tank, index, target);
        AimOut(tank, side, away);
        if (!ShotStart(tank, target, away, g_Reach[WEAPON_BULLET], start, room))
        {
            g_Covered[g_Size][side]++;
            continue;
        }
        float end[3];
        end = away;
        ScaleVector(end, -TRACE_ON * scale);
        AddVectors(target, end, end);
        TR_TraceRayFilter(start, end, MASK_SHOT, RayType_EndPoint, Filter_Tank, tank);
        CountTrace(index, side, WEAPON_BULLET, TR_GetEntityIndex() == tank || BulletBeside(tank, start, end), room, start);
        TR_ClipRayToEntity(start, end, MASK_SOLID, RayType_EndPoint, tank);
        CountTrace(index, side, WEAPON_BOX, TR_DidHit(), room, start);
        SideOut(tank, side, away);
        for (int axis = 0; axis < 3; axis++)
        {
            start[axis] = target[axis] + away[axis] * room;
            end[axis] = target[axis] - away[axis] * TRACE_ON * scale;
        }
        TR_ClipRayToEntity(start, end, MASK_SOLID, RayType_EndPoint, tank);
        g_Straight[0]++;
        g_Straight[1] += TR_DidHit() ? 1 : 0;
    }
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

void FireAt(int tank, int standIn, int kind, int weapon, int side, int index)
{
    float target[3];
    float away[3];
    float start[3];
    float room;
    PointInWorld(tank, index, target);
    AimOut(tank, side, away);
    if (!ShotStart(tank, target, away, g_Reach[weapon], start, room))
    {
        return;
    }
    float velocity[3];
    float speed = FlyIn(away, g_Speeds[weapon], velocity);
    float time = room / speed;
    if (side != SIDE_TOP)
    {
        float lift = LiftOver(tank, target, start, away, g_Bodies[weapon]);
        start[2] += lift;
        target[2] += lift;
    }
    if (kind == KIND_DRIVE)
    {
        // Where the point will be when the shot gets there.
        float ahead[3];
        ahead = g_Velocity;
        ScaleVector(ahead, time);
        AddVectors(start, ahead, start);
        AddVectors(target, ahead, target);
    }
    float pull = 0.5 * FindConVar("sv_gravity").FloatValue * g_Falls[weapon];
    if (!FindWay(tank, start, target, away, g_Bodies[weapon], pull * time * time, side != SIDE_TOP))
    {
        g_BehindGround++;
        return;
    }
    time = GetVectorDistance(start, target) / speed;
    if (side != SIDE_TOP)
    {
        // It falls on its way: it comes down to the point.
        start[2] += pull * time * time;
    }
    int launcher = weapon == WEAPON_ROCKET ? LAUNCHER_ROCKET : LAUNCHER_DIRECT;
    int entity = weapon == WEAPON_PIPE || weapon == WEAPON_ARROW ? LaunchByGame(weapon, standIn, start, velocity) : MakeRocket(standIn, launcher, start, velocity);
    Watch(entity, kind, weapon, side, index, start, target);
}

// Rockets that do not aim at the Tank: down to the floor at a distance from its
// side (KIND_FLOOR), or past its edge at a distance and down behind it.
void FireBeside(int tank, int standIn, int kind, int launcher, int side, int row)
{
    float axes[3][3];
    TankAxes(tank, axes);
    float scale = GetEntPropFloat(tank, Prop_Send, "m_flModelScale");
    // The middle of the side, half way up.
    float model[3];
    for (int axis = 0; axis < 3; axis++)
    {
        model[axis] = (g_ModelMins[axis] + g_ModelMaxs[axis]) * 0.5;
    }
    int along = side / 2;
    int across = 1 - along;
    bool least = side == SIDE_BACK || side == SIDE_RIGHT;
    float start[3];
    float away[3];
    if (kind == KIND_FLOOR)
    {
        model[along] = least ? g_ModelMins[along] - g_Distances[row] / scale : g_ModelMaxs[along] + g_Distances[row] / scale;
        ToWorld(tank, model, start);
        if (TR_PointOutsideWorld(start) || IsInWall(tank, start))
        {
            return;
        }
        away = view_as<float>({ 0.0, 0.0, 1.0 });
    }
    else
    {
        // Past one edge on the first pair of sides, past the other on the next.
        bool low = side == SIDE_FRONT || side == SIDE_LEFT;
        model[across] = low ? g_ModelMins[across] - g_Pasts[row] / scale : g_ModelMaxs[across] + g_Pasts[row] / scale;
        model[along] = least ? g_ModelMins[along] : g_ModelMaxs[along];
        float edge[3];
        ToWorld(tank, model, edge);
        SideOut(tank, side, away);
        float room;
        away[2] += 0.35;
        NormalizeVector(away, away);
        if (!ShotStart(tank, edge, away, 200.0, start, room))
        {
            return;
        }
    }
    float velocity[3];
    FlyIn(away, launcher == LAUNCHER_ROCKET ? 1100.0 : (launcher == LAUNCHER_DIRECT ? 1980.0 : 5148.0), velocity);
    Watch(MakeRocket(standIn, launcher, start, velocity), kind, launcher, side, row, start, start);
}

bool IsInWall(int tank, const float place[3])
{
    float end[3];
    end = place;
    end[2] -= FLOOR_DEEP;
    TR_TraceRayFilter(place, end, MASK_SOLID, RayType_EndPoint, Filter_World, tank);
    return TR_StartSolid() || !TR_DidHit();
}

void Watch(int entity, int kind, int weapon, int side, int what, const float start[3], const float target[3])
{
    Shot shot;
    shot.ref = entity != -1 ? EntIndexToEntRef(entity) : INVALID_ENT_REFERENCE;
    shot.kind = kind;
    shot.weapon = weapon;
    shot.side = side;
    shot.what = what;
    shot.other = -1;
    shot.firedAt = GetGameTime();
    shot.start = start;
    shot.target = target;
    shot.passed = INVALID_ENT_REFERENCE;
    g_Shots.PushArray(shot);
    if (entity == -1)
    {
        return;
    }
    SDKHook(entity, SDKHook_StartTouch, OnShotTouch);
    SDKHook(entity, SDKHook_Touch, OnShotTouch);
}

int ShotRow(int entity)
{
    return entity > MaxClients && IsValidEntity(entity) ? g_Shots.FindValue(EntIndexToEntRef(entity), Shot::ref) : -1;
}

// A shot flies on through what is not solid (flag 4), a trigger (8) or not networked (a map's triggers).
bool IsSolid(int entity)
{
    return HasEntProp(entity, Prop_Send, "m_usSolidFlags") && (GetEntProp(entity, Prop_Send, "m_usSolidFlags") & 12) == 0;
}

public Action OnShotTouch(int entity, int other)
{
    int row = ShotRow(entity);
    int tank = EntRefToEntIndex(g_TankRef);
    if (row == -1 || tank == INVALID_ENT_REFERENCE || other < 0)
    {
        return Plugin_Continue;
    }
    if (other > 0 && other != tank && !IsSolid(other))
    {
        g_Shots.Set(row, EntIndexToEntRef(other), Shot::passed);
        return Plugin_Continue;
    }
    Shot shot;
    g_Shots.GetArray(row, shot);
    if (shot.other != -1)
    {
        return Plugin_Continue;
    }
    float place[3];
    GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", place);
    shot.other = other;
    shot.touched = other == tank;
    shot.seenGap = SeenGap(tank, place);
    shot.boxGap = BoxGap(tank, place);
    shot.flew = GetVectorDistance(shot.start, place);
    g_Shots.SetArray(row, shot);
    return Plugin_Continue;
}

// Nothing hurts the Tank but the test's own last blow.
public Action OnTankDamage(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    if (g_Killing)
    {
        return Plugin_Continue;
    }
    int row = ShotRow(inflictor);
    if (row != -1)
    {
        Shot shot;
        g_Shots.GetArray(row, shot);
        shot.hurt += damage;
        shot.blows++;
        g_Shots.SetArray(row, shot);
    }
    else if (g_StrayBlows++ < 10)
    {
        char class[64] = "nothing";
        if (inflictor >= 0 && IsValidEntity(inflictor))
        {
            GetEntityClassname(inflictor, class, sizeof(class));
        }
        PrintToServer("[TANKHIT] a blow of no known shot: by=%s damage=%.0f", class, damage);
    }
    damage = 0.0;
    return Plugin_Handled;
}
