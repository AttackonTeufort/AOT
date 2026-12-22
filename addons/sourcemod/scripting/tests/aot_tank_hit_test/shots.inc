// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The Tank hit test's shots: planned as rows of g_Plan, fired a few each tick,
// watched until they touch something, counted at the end of a stop (count.inc).
// Included from tests/aot_tank_hit_test.sp.

#define SHOTS_A_TICK 16
// Points a volley at the driving Tank takes of those a stop takes: one in this many.
#define VOLLEY_SHARE 12
// How far behind the seen surface a trace still looks for the Tank, at TF2's own size.
#define TRACE_ON 60.0
#define ROOM_LEAST 40.0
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
}

ArrayList g_Shots;
// [kind, weapon, side, what], fired from the end.
ArrayList g_Plan;
int g_Launchers[LAUNCHERS] = { INVALID_ENT_REFERENCE, ... };
int g_RocketDamage;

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
    for (int shot = 0; shot < SHOTS_A_TICK && g_Plan.Length > 0; shot++)
    {
        int row = g_Plan.Length - 1;
        int kind = g_Plan.Get(row, 0);
        int weapon = g_Plan.Get(row, 1);
        int side = g_Plan.Get(row, 2);
        int what = g_Plan.Get(row, 3);
        g_Plan.Erase(row);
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
        SideOut(tank, side, away);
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
        CountTrace(index, side, WEAPON_BULLET, TR_GetEntityIndex() == tank, room, start);
        TR_ClipRayToEntity(start, end, MASK_SOLID, RayType_EndPoint, tank);
        CountTrace(index, side, WEAPON_BOX, TR_DidHit(), room, start);
    }
}

void FireAt(int tank, int standIn, int kind, int weapon, int side, int index)
{
    float target[3];
    float away[3];
    float start[3];
    float room;
    PointInWorld(tank, index, target);
    SideOut(tank, side, away);
    if (!ShotStart(tank, target, away, g_Reach[weapon], start, room))
    {
        return;
    }
    if (kind == KIND_DRIVE)
    {
        // Where the point will be when the shot gets there.
        float ahead[3];
        ahead = g_Velocity;
        ScaleVector(ahead, room / g_Speeds[weapon]);
        AddVectors(start, ahead, start);
    }
    float velocity[3];
    velocity = away;
    ScaleVector(velocity, -g_Speeds[weapon]);
    int launcher = weapon == WEAPON_ROCKET ? LAUNCHER_ROCKET : LAUNCHER_DIRECT;
    int entity;
    switch (weapon)
    {
        case WEAPON_PIPE: entity = MakeProjectile("tf_projectile_pipe", standIn, LAUNCHER_ROCKET, start, velocity);
        case WEAPON_ARROW: entity = MakeProjectile("tf_projectile_arrow", standIn, LAUNCHER_ROCKET, start, velocity);
        default: entity = MakeProjectile("tf_projectile_rocket", standIn, launcher, start, velocity);
    }
    Watch(entity, kind, weapon, side, index);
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
    float velocity[3];
    if (kind == KIND_FLOOR)
    {
        model[along] = least ? g_ModelMins[along] - g_Distances[row] / scale : g_ModelMaxs[along] + g_Distances[row] / scale;
        ToWorld(tank, model, start);
        if (TR_PointOutsideWorld(start) || IsInWall(tank, start))
        {
            return;
        }
        velocity = view_as<float>({ 0.0, 0.0, -1.0 });
    }
    else
    {
        // Past one edge on the first pair of sides, past the other on the next.
        bool low = side == SIDE_FRONT || side == SIDE_LEFT;
        model[across] = low ? g_ModelMins[across] - g_Pasts[row] / scale : g_ModelMaxs[across] + g_Pasts[row] / scale;
        model[along] = least ? g_ModelMins[along] : g_ModelMaxs[along];
        float edge[3];
        ToWorld(tank, model, edge);
        float away[3];
        SideOut(tank, side, away);
        float room;
        away[2] += 0.35;
        NormalizeVector(away, away);
        if (!ShotStart(tank, edge, away, 200.0, start, room))
        {
            return;
        }
        velocity = away;
        NegateVector(velocity);
    }
    ScaleVector(velocity, launcher == LAUNCHER_ROCKET ? 1100.0 : (launcher == LAUNCHER_DIRECT ? 1980.0 : 5148.0));
    Watch(MakeProjectile("tf_projectile_rocket", standIn, launcher, start, velocity), kind, launcher, side, row);
}

bool IsInWall(int tank, const float place[3])
{
    float end[3];
    end = place;
    end[2] -= FLOOR_DEEP;
    TR_TraceRayFilter(place, end, MASK_SOLID, RayType_EndPoint, Filter_World, tank);
    return TR_StartSolid() || !TR_DidHit();
}

// The weapon a rocket comes from: TF2 takes its blast radius from it. The
// Direct Hit as TF2 has it, and once more with the x1000 server's radius.
int Launcher(int standIn, int launcher)
{
    int weapon = EntRefToEntIndex(g_Launchers[launcher]);
    if (weapon != INVALID_ENT_REFERENCE)
    {
        return weapon;
    }
    weapon = CreateEntityByName(launcher == LAUNCHER_ROCKET ? "tf_weapon_rocketlauncher" : "tf_weapon_rocketlauncher_directhit");
    SetEntProp(weapon, Prop_Send, "m_iItemDefinitionIndex", launcher == LAUNCHER_ROCKET ? 18 : 127);
    SetEntProp(weapon, Prop_Send, "m_iEntityLevel", 1);
    SetEntProp(weapon, Prop_Send, "m_iEntityQuality", 6);
    SetEntProp(weapon, Prop_Send, "m_bInitialized", 1);
    SetEntPropEnt(weapon, Prop_Send, "m_hOwnerEntity", standIn);
    SetEntProp(weapon, Prop_Send, "m_iTeamNum", HumanSide());
    DispatchSpawn(weapon);
    if (launcher == LAUNCHER_X1000)
    {
        SetVariantString("self.AddAttribute(\"Blast radius decreased\", 0.01, -1)");
        AcceptEntityInput(weapon, "RunScriptCode");
    }
    SetVariantString("printl(\"[TANKHIT] LAUNCHER \" + self.GetClassname() + \" blast radius x\" + self.GetAttribute(\"Blast radius decreased\", 1.0))");
    AcceptEntityInput(weapon, "RunScriptCode");
    g_Launchers[launcher] = EntIndexToEntRef(weapon);
    return weapon;
}

int MakeProjectile(const char[] class, int standIn, int launcher, const float start[3], const float velocity[3])
{
    int entity = CreateEntityByName(class);
    int weapon = Launcher(standIn, launcher);
    float angles[3];
    GetVectorAngles(velocity, angles);
    SetEntPropEnt(entity, Prop_Send, "m_hOwnerEntity", standIn);
    SetEntProp(entity, Prop_Send, "m_iTeamNum", HumanSide());
    if (HasEntProp(entity, Prop_Send, "m_hLauncher"))
    {
        SetEntPropEnt(entity, Prop_Send, "m_hLauncher", weapon);
    }
    if (HasEntProp(entity, Prop_Send, "m_hOriginalLauncher"))
    {
        SetEntPropEnt(entity, Prop_Send, "m_hOriginalLauncher", weapon);
    }
    if (StrEqual(class, "tf_projectile_pipe"))
    {
        SetEntPropEnt(entity, Prop_Send, "m_hThrower", standIn);
    }
    else if (StrEqual(class, "tf_projectile_arrow"))
    {
        SetEntProp(entity, Prop_Send, "m_iProjectileType", 8);
    }
    TeleportEntity(entity, start, angles, NULL_VECTOR);
    DispatchSpawn(entity);
    // An arrow is one of TF2's rockets too: its damage is in the same place.
    if (!StrEqual(class, "tf_projectile_pipe"))
    {
        SetEntDataFloat(entity, g_RocketDamage, launcher == LAUNCHER_ROCKET ? 90.0 : 112.0, true);
    }
    else if (HasEntProp(entity, Prop_Send, "m_flDamage"))
    {
        SetEntPropFloat(entity, Prop_Send, "m_flDamage", 100.0);
    }
    TeleportEntity(entity, NULL_VECTOR, NULL_VECTOR, velocity);
    return entity;
}

void Watch(int entity, int kind, int weapon, int side, int what)
{
    Shot shot;
    shot.ref = EntIndexToEntRef(entity);
    shot.kind = kind;
    shot.weapon = weapon;
    shot.side = side;
    shot.what = what;
    shot.other = -1;
    g_Shots.PushArray(shot);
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
    if (row == -1 || tank == INVALID_ENT_REFERENCE || other < 0 || (other > 0 && other != tank && !IsSolid(other)))
    {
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
    damage = 0.0;
    return Plugin_Handled;
}
