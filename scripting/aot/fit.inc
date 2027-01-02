// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_FIT_INCLUDED
    #endinput
#endif
#define _AOT_FIT_INCLUDED

// AOT: giants that do not fit through a spawn room door.
// Included from aot.sp.

// Giant robots on normal maps. A giant is 1.75 times a normal robot, and its
// collision hull grows with it: 84 units wide and 143.5 tall. MvM maps are
// built for that; the spawn room doors of a normal map are not. The self-test
// found giants pinned at the exit door of BLU's first spawn on 2Fort (130
// units tall), stalled in BLU's second spawn on 2Fort and wedged against a
// door frame of BLU's spawn on Foundry, unhurtable all the while, so the wave
// never ended. A giant that stands still in its spawn room is shrunk with the
// game's own model scale input, which shrinks its hull too, until it fits;
// once it is out of the spawn room with room around it, it gets its size
// back. Only on AOT maps: a Mission or Expedition on an MvM map is left to
// TF2. A robot still in its spawn room after that is the last resort's
// (stuck.inc). With aot_giant_grow on, giants leave the spawn room at normal
// size from the start and grow outside it (giant_grow.inc).
//
// Slopes and walls: a spawn point is placed for a normal player, so a giant
// spawned on a slope, or next to a wall, has part of its box in the world and
// cannot take a step. Such a robot is lifted or moved to where it stands free
// at once (SettleAotRobot), and a giant grows back on a slope at the height
// its full size stands (RegrowAotRobot). A giant that cannot get past
// something out on the map (a railing) is shrunk there too (stuck_field.inc).

#define AOT_FIT_CHECK 0.5
// A robot that has not moved this far in AOT_FIT_AFTER seconds is
// stuck. A giant walks about 115 units a second.
#define AOT_FIT_RADIUS 64.0
#define AOT_FIT_AFTER 4.0
// Seconds out of the spawn room before a shrunk giant may grow back.
#define AOT_FIT_REGROW_AFTER 2.0
// Room the full size needs around it before it comes back, so a giant does
// not grow back in a corridor and wedge again.
#define AOT_FIT_MARGIN 16.0

// The sizes tried, one after the other: 1.3 still reads as a giant (60 wide,
// 107 tall, under 2Fort's 114-unit exit door), 1.0 is a normal robot.
float g_AotFitSteps[] = { 1.3, 1.0 };

float g_NextAotFitAt;
int g_AotFitUser[MAXPLAYERS + 1];
float g_AotFitScale[MAXPLAYERS + 1];
int g_AotFitStep[MAXPLAYERS + 1];
float g_AotFitAnchor[MAXPLAYERS + 1][3];
float g_AotFitAnchorAt[MAXPLAYERS + 1];
float g_AotFitOutsideAt[MAXPLAYERS + 1];
bool g_AotFitRegrown[MAXPLAYERS + 1];
int g_AotFitSettles[MAXPLAYERS + 1];
// Shrunk where it could not get past something outside the spawn room
// (stuck_field.inc): it grows back only this far from there.
bool g_AotFitHeld[MAXPLAYERS + 1];
float g_AotFitHold[MAXPLAYERS + 1][3];
#define AOT_FIT_HOLD_DISTANCE 384.0
// A normal map's way can have one narrow place after another: on
// cp_process_final a giant grew back between five of them, wedged at the next
// one for about 3 seconds and shrank again, all the way to the middle point
// (issue #93). It grows back this many times a life; shrunk out on the map
// once more, it keeps the smaller size for the rest of that life.
#define AOT_FIT_FIELD_REGROWS 1
int g_AotFitFieldShrinks[MAXPLAYERS + 1];
bool g_AotFitKept[MAXPLAYERS + 1];
// Made normal size in its spawn room (giant_grow.inc): it grows the first
// moment it is out with room, not AOT_FIT_REGROW_AFTER later.
bool g_AotFitGrow[MAXPLAYERS + 1];

// Over this many seconds when over is above 0; the size is then checked once
// the change is over (giant_grow.inc), not here.
void SetAotRobotScale(int client, float scale, float over = 0.0)
{
    float value[3];
    value[0] = scale;
    value[1] = over;
    SetVariantVector3D(value);
    AcceptEntityInput(client, "SetModelScale");
    if (over <= 0.0 && FloatAbs(GetEntPropFloat(client, Prop_Send, "m_flModelScale") - scale) > 0.01)
    {
        SetEntPropFloat(client, Prop_Send, "m_flModelScale", scale);
    }
}

bool AotFitTraceFilter(int entity, int contentsMask, any self)
{
    return entity != self && (entity < 1 || entity > MaxClients);
}

// Whether a robot of this size would have room at origin (its feet), with a
// margin, on flat ground. Other players do not count. On a slope the box's
// uphill edge sits in the ground, so this says no: FindAotRobotStandAt finds
// the height where it stands.
bool HasAotRobotRoomAt(int client, const float origin[3], float scale, float margin)
{
    float mins[3];
    float maxs[3];
    GetAotRobotBox(scale, margin, mins, maxs);
    mins[2] = 1.0;
    TR_TraceHullFilter(origin, origin, mins, maxs, MASK_PLAYERSOLID, AotFitTraceFilter, client);
    return !TR_DidHit() && !TR_StartSolid();
}

// A robot's box at this size: TF2's player box (48 wide, 82 tall) times the
// model scale, plus a margin all round.
void GetAotRobotBox(float scale, float margin, float mins[3], float maxs[3])
{
    float half = 24.0 * scale + margin;
    mins[0] = -half;
    mins[1] = -half;
    mins[2] = 0.0;
    maxs[0] = half;
    maxs[1] = half;
    maxs[2] = 82.0 * scale + margin;
}

// Slopes. TF2's player box is a box, square to the world: on a slope it rests
// on its uphill edge, with its feet in the air above the ground under its
// middle. A spawn point is placed for a normal player, on the ground; a giant
// spawned there (84 wide instead of 48) has its uphill side in the slope, or
// in a wall a normal player clears, and cannot move at all. Up to 45 degrees
// (TF2's limit for walking) the ground under the box's edge is at most half
// its width above its middle, plus a stair step.
#define AOT_STAND_STEP 18.0
// Ground steeper than this cannot be stood on (TF2's walkable limit).
#define AOT_STAND_FLOOR 0.7
// When lifting is not enough: places this far apart around it, in rings.
#define AOT_STAND_RING 16.0
#define AOT_STAND_RINGS 3
// Moves per life at most, so a robot cannot bounce between two places.
#define AOT_STAND_MOVES 3

// Where a robot of this size stands at point: the box lowered from above
// until it rests on the ground, so on a slope it is lifted just enough and on
// flat ground it is where it was. False when it has no room there even lifted,
// or the ground there is too steep to stand on.
bool FindAotRobotStandAt(int client, const float point[3], float scale, float margin, float stand[3])
{
    float mins[3];
    float maxs[3];
    GetAotRobotBox(scale, margin, mins, maxs);
    float top[3];
    top = point;
    top[2] += maxs[0] + AOT_STAND_STEP;
    TR_TraceHullFilter(top, top, mins, maxs, MASK_PLAYERSOLID, AotFitTraceFilter, client);
    if (TR_DidHit() || TR_StartSolid())
    {
        return false;
    }
    float bottom[3];
    bottom = point;
    bottom[2] -= AOT_STAND_STEP;
    TR_TraceHullFilter(top, bottom, mins, maxs, MASK_PLAYERSOLID, AotFitTraceFilter, client);
    if (TR_StartSolid())
    {
        return false;
    }
    if (TR_DidHit())
    {
        float normal[3];
        TR_GetPlaneNormal(INVALID_HANDLE, normal);
        if (normal[2] < AOT_STAND_FLOOR)
        {
            return false;
        }
    }
    TR_GetEndPosition(stand);
    return true;
}

// Whether a robot's box pokes into the world where it stands.
bool IsAotRobotWedged(int client)
{
    float origin[3];
    GetClientAbsOrigin(client, origin);
    return !HasAotRobotRoomAt(client, origin, GetEntPropFloat(client, Prop_Send, "m_flModelScale"), 0.0);
}

// The same spawn point wedges robot after robot (cp_process_final and
// cp_badlands: nearly every robot), so the log line comes once for each spot
// and map, with where it is.
#define AOT_SETTLE_SPOTS 32
#define AOT_SETTLE_SPOT_RADIUS 32.0
float g_AotSettleSpots[AOT_SETTLE_SPOTS][3];
int g_AotSettleSpotCount;
char g_AotSettleSpotMap[PLATFORM_MAX_PATH];

bool IsAotSettleSpotNew(const float origin[3])
{
    if (!StrEqual(g_AotSettleSpotMap, g_AotMap))
    {
        strcopy(g_AotSettleSpotMap, sizeof(g_AotSettleSpotMap), g_AotMap);
        g_AotSettleSpotCount = 0;
    }
    for (int spot = 0; spot < g_AotSettleSpotCount; spot++)
    {
        if (SquareRoot(Pow(origin[0] - g_AotSettleSpots[spot][0], 2.0) + Pow(origin[1] - g_AotSettleSpots[spot][1], 2.0)) < AOT_SETTLE_SPOT_RADIUS)
        {
            return false;
        }
    }
    if (g_AotSettleSpotCount >= AOT_SETTLE_SPOTS)
    {
        return false;
    }
    g_AotSettleSpots[g_AotSettleSpotCount] = origin;
    g_AotSettleSpotCount++;
    return true;
}

// A robot whose box pokes into a slope or a wall where it stands (a giant on
// a spawn point made for a normal player) is put where it stands free: lifted
// off the slope, else the nearest place around it on this side of any wall.
// False when there is none.
bool SettleAotRobot(int client, const char[] why)
{
    float origin[3];
    GetClientAbsOrigin(client, origin);
    float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    float stand[3];
    bool found = FindAotRobotStandAt(client, origin, scale, 0.0, stand);
    // Sideways from the middle of the box, at a step's height, so a place
    // behind a wall or a railing does not count.
    float eye[3];
    eye = origin;
    eye[2] += AOT_STAND_STEP + 4.0;
    for (int ring = 1; ring <= AOT_STAND_RINGS && !found; ring++)
    {
        for (int side = 0; side < 8 && !found; side++)
        {
            float angle = side * 45.0 * FLOAT_PI / 180.0;
            float point[3];
            point[0] = origin[0] + Cosine(angle) * ring * AOT_STAND_RING;
            point[1] = origin[1] + Sine(angle) * ring * AOT_STAND_RING;
            point[2] = origin[2];
            float reach[3];
            reach = point;
            reach[2] = eye[2];
            TR_TraceRayFilter(eye, reach, MASK_PLAYERSOLID, RayType_EndPoint, AotFitTraceFilter, client);
            if (TR_DidHit() || TR_StartSolid())
            {
                continue;
            }
            found = FindAotRobotStandAt(client, point, scale, 0.0, stand);
        }
    }
    if (!found)
    {
        AotTrace("robot_settle_none", "client=%d scale=%.2f why=%s x=%.0f y=%.0f z=%.0f", client, scale, why, origin[0], origin[1], origin[2]);
        return false;
    }
    TeleportEntity(client, stand, NULL_VECTOR, NULL_VECTOR);
    if (IsAotSettleSpotNew(origin))
    {
        LogMessage("AOT: %N stood wedged in a slope or a wall on %s (%s) at %.0f %.0f %.0f, size %.2f; moved %.0f units up and %.0f across (said once for each spot on this map)",
            client, g_AotMap, why, origin[0], origin[1], origin[2], scale + 0.005, stand[2] - origin[2],
            SquareRoot(Pow(stand[0] - origin[0], 2.0) + Pow(stand[1] - origin[1], 2.0)));
    }
    AotTrace("robot_settle", "client=%d scale=%.2f why=%s from=%.0f,%.0f,%.0f to=%.0f,%.0f,%.0f", client, scale, why,
        origin[0], origin[1], origin[2], stand[0], stand[1], stand[2]);
    return true;
}

// Sentry Busters do not wait. TF2 makes a buster blow up where it stands as
// soon as it gets stuck, after about two seconds, so a buster wedged in a
// spawn room door or on a railing went off there and hurt nobody; at 1.3 it
// still wedged on normal maps. A buster is made normal size the moment it is
// seen, anywhere, and never grows back. Its blast does not depend on its size.
// Being small, it is also made immune to knockback and airblast, so it cannot
// be pushed off its path the way a normal robot can.
bool g_AotFitBuster[MAXPLAYERS + 1];

bool IsAotSentryBuster(int client)
{
    char model[PLATFORM_MAX_PATH];
    GetClientModel(client, model, sizeof(model));
    return StrContains(model, "bot_sentry_buster", false) != -1;
}

void FitAotSentryBuster(int client)
{
    g_AotFitBuster[client] = true;
    int last = sizeof(g_AotFitSteps) - 1;
    float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    g_AotFitScale[client] = scale;
    g_AotFitStep[client] = last + 1;
    g_AotFitRegrown[client] = true;
    if (scale > g_AotFitSteps[last] + 0.01)
    {
        SetAotRobotScale(client, g_AotFitSteps[last]);
    }
    AddAotPlayerAttribute(client, "damage force reduction", 0.0);
    AddAotPlayerAttribute(client, "airblast vulnerability multiplier", 0.0);
    AddAotPlayerAttribute(client, "airblast vertical vulnerability multiplier", 0.0);
    AotTrace("buster_fit", "client=%d from=%.2f to=%.2f immune=1", client, scale, g_AotFitSteps[last]);
}

void ResetAotFit(int client, int userid)
{
    g_AotFitUser[client] = userid;
    g_AotFitScale[client] = 0.0;
    g_AotFitStep[client] = 0;
    g_AotFitAnchorAt[client] = 0.0;
    g_AotFitOutsideAt[client] = 0.0;
    g_AotFitRegrown[client] = false;
    g_AotFitSettles[client] = 0;
    g_AotFitHeld[client] = false;
    g_AotFitFieldShrinks[client] = 0;
    g_AotFitKept[client] = false;
    g_AotFitBuster[client] = false;
    g_AotFitGrow[client] = false;
}

// TF2 keeps a robot's player, and its userid, from one life to the next. A
// giant that died shrunk kept its full size here, and the next robot on that
// player, a normal one, "grew back" to it 2 seconds out of the spawn room
// (players: normal robots at giant size). Each life starts afresh: at its
// spawn (modes.inc), and once the tick sees it dead. Everything is cleared
// here, not at the tick's next look, so nothing of the last life is left for
// up to a tick; g_AotFitLife tells a timer of the last life (giant_grow.inc)
// that its life is over.
int g_AotFitLife[MAXPLAYERS + 1];

void ForgetAotFitLife(int client)
{
    ResetAotFit(client, 0);
    g_AotFitLife[client]++;
}

// A shrunk giant out of its spawn room grows back where its full size has
// room. On a slope it is lifted to where the full size stands, so it does not
// grow into the slope and stick there.
bool RegrowAotRobot(int client, const float origin[3], float over = 0.0)
{
    float full = g_AotFitScale[client];
    if (g_AotFitKept[client] || (g_AotFitHeld[client] && GetVectorDistance(origin, g_AotFitHold[client]) < AOT_FIT_HOLD_DISTANCE))
    {
        return false;
    }
    if (!HasAotRobotRoomAt(client, origin, full, AOT_FIT_MARGIN))
    {
        float roomy[3];
        float stand[3];
        if (!(GetEntityFlags(client) & FL_ONGROUND) || !FindAotRobotStandAt(client, origin, full, AOT_FIT_MARGIN, roomy)
            || !FindAotRobotStandAt(client, origin, full, 0.0, stand))
        {
            return false;
        }
        TeleportEntity(client, stand, NULL_VECTOR, NULL_VECTOR);
        AotTrace("robot_regrow_slope", "client=%d lift=%.0f", client, stand[2] - origin[2]);
    }
    SetAotRobotScale(client, full, over);
    g_AotFitRegrown[client] = true;
    g_AotFitHeld[client] = false;
    AotTrace("robot_regrow", "client=%d scale=%.2f", client, full);
    return true;
}

// One size down for a robot that cannot get past something; false when it
// is as small as it goes. after ends the log line.
bool ShrinkAotRobot(int client, const char[] where, const char[] after = "")
{
    float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    // From its size now, not from the last step: a giant that shrank in its
    // spawn room and grew back outside must be able to shrink again at the
    // next doorway (cp_badlands: four giants stuck for a whole wave).
    int step = 0;
    while (step < sizeof(g_AotFitSteps) && g_AotFitSteps[step] >= scale - 0.01)
    {
        step++;
    }
    if (step >= sizeof(g_AotFitSteps))
    {
        return false;
    }
    // For the host check (tools/host-check-size.ts): a normal robot shrunk from
    // the size the map gave it with its flag, which robot_size.inc puts back first.
    bool mapSize = !IsAotGiant(client) && IsAotSizedByMap(client) && scale > 1.31;
    // Grown back to full size, it starts again from there. A Sentry Buster
    // never grows back (FitAotSentryBuster).
    if (g_AotFitScale[client] <= 0.0 || (g_AotFitRegrown[client] && scale >= g_AotFitScale[client] - 0.01))
    {
        g_AotFitScale[client] = scale;
    }
    g_AotFitStep[client] = step + 1;
    if (!IsAotSentryBuster(client))
    {
        g_AotFitRegrown[client] = false;
    }
    g_AotFitOutsideAt[client] = 0.0;
    SetAotRobotScale(client, g_AotFitSteps[step]);
    // SourceMod cuts digits off: 1.3 printed as 1.29.
    LogMessage("AOT: %N could not get on %s %s; shrunk from %.2f to %.2f%s", client, g_AotMap, where, scale + 0.005,
        g_AotFitSteps[step] + 0.005, after);
    AotTrace("robot_fit", "client=%d from=%.2f to=%.2f map_size=%d where=%s", client, scale, g_AotFitSteps[step], mapSize ? 1 : 0, where);
    return true;
}

void TickAotGiantFit()
{
    if (!g_AotRuntime || GameRules_GetRoundState() != RoundState_RoundRunning || !AotDue(g_NextAotFitAt, AOT_FIT_CHECK))
    {
        return;
    }
    float now = GetGameTime();
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotRobot(client))
        {
            ForgetAotFitLife(client);
            continue;
        }
        int userid = GetClientUserId(client);
        if (g_AotFitUser[client] != userid)
        {
            ResetAotFit(client, userid);
        }
        CheckAotRobotSize(client);
        if (!g_AotFitBuster[client] && IsAotSentryBuster(client))
        {
            FitAotSentryBuster(client);
        }
        bool inSpawn = TF2_IsPlayerInCondition(client, TFCond_UberchargedHidden);
        float origin[3];
        GetClientAbsOrigin(client, origin);
        if (!inSpawn)
        {
            g_AotFitAnchorAt[client] = 0.0;
            if (g_AotFitScale[client] <= 0.0 || g_AotFitRegrown[client])
            {
                continue;
            }
            if (g_AotFitGrow[client])
            {
                GrowAotGiant(client, origin);
                continue;
            }
            if (g_AotFitOutsideAt[client] <= 0.0)
            {
                g_AotFitOutsideAt[client] = now;
                continue;
            }
            if (now - g_AotFitOutsideAt[client] >= AOT_FIT_REGROW_AFTER)
            {
                RegrowAotRobot(client, origin);
            }
            continue;
        }
        g_AotFitOutsideAt[client] = 0.0;
        // Wedged in a slope or a wall where it spawned: it cannot take a
        // step, so it is put where it stands free at once, at its full size.
        if (g_AotFitSettles[client] < AOT_STAND_MOVES && IsAotRobotWedged(client))
        {
            g_AotFitSettles[client]++;
            if (SettleAotRobot(client, "spawn"))
            {
                g_AotFitAnchorAt[client] = 0.0;
                continue;
            }
            // Nowhere to stand at this size: one size down now, not after
            // AOT_FIT_AFTER, and the next tick tries again.
            if (ShrinkAotRobot(client, "free of the slope or wall it spawned in"))
            {
                g_AotFitAnchorAt[client] = now;
                continue;
            }
        }
        // Across the ground only: a giant jumping on a spawn room's ramp or
        // stairs gets no nearer the door.
        if (g_AotFitAnchorAt[client] <= 0.0
            || SquareRoot(Pow(origin[0] - g_AotFitAnchor[client][0], 2.0) + Pow(origin[1] - g_AotFitAnchor[client][1], 2.0)) > AOT_FIT_RADIUS)
        {
            g_AotFitAnchor[client] = origin;
            g_AotFitAnchorAt[client] = now;
            continue;
        }
        if (now - g_AotFitAnchorAt[client] < AOT_FIT_AFTER)
        {
            continue;
        }
        g_AotFitAnchorAt[client] = now;
        ShrinkAotRobot(client, "out of its spawn room");
    }
}
