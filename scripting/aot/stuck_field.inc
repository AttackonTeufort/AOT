// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_STUCK_FIELD_INCLUDED
    #endinput
#endif
#define _AOT_STUCK_FIELD_INCLUDED

// AOT: robots out on the map that walk into something and stay there.
// Included from aot.sp, after stuck_exits.inc and bomb_deploy.inc.
//
// A normal map's navigation mesh is made for a normal player: TF2's
// nav_generate tests the way between two places with a small box from a
// step's height to a crouching player's, so a railing that is open below its
// handrail (cp_badlands' balconies and bridges) is no wall to it, and the
// mesh joins the two sides. A robot then walks into the handrail and stays
// there, and a giant, 84 units wide, scrapes along railings and door frames
// that a normal player clears. Players report robots standing at railings on
// cp_badlands.
//
// A robot outside its spawn room that keeps walking (its own input says so)
// without moving, and has not got AOT_FIELD_RADIUS away in AOT_FIELD_AFTER
// seconds, is helped:
//   1. a giant is made one size smaller (fit.inc), and grows back once it is
//      well past that place, once a life; shrunk there again, it keeps the
//      smaller size (AOT_FIT_FIELD_REGROWS);
//   2. a robot as small as it goes is put on the nearest area of the
//      navigation mesh ahead of it, the way it was walking, where it has room
//      to stand: past the railing. After AOT_FIELD_HOPS times in one life
//      only every AOT_FIELD_AGAIN seconds: on cp_degrootkeep a robot whose
//      tries were used up stood at a wall until a player found it (#130).
// The map stays as it is, so the next robot walks into the same thing: on
// pl_enclosure_final 72 of them stood at one ledge for AOT_FIELD_AFTER seconds
// each (#128). Where AOT_PLACE_KNOWN robots were put past something on this
// map (stuck_places.inc), the next ones are after AOT_FIELD_KNOWN_AFTER
// seconds, and to where a robot before them got away from there.
// A robot that stands still on purpose (a Sniper aiming, an Engineer
// building, a deploying bomb carrier, a taunt or a stun) is not walking, so
// it is left alone. Each step writes a trace line, so a test sees it.

#define AOT_FIELD_CHECK 0.5
#define AOT_FIELD_AFTER 5.0
#define AOT_FIELD_RADIUS 48.0
// Up or down this far is another floor (a lift, a drop), not a jump (about
// 50) or a slide on a slope.
#define AOT_FIELD_RISE 96.0
// Share of its input in that time that must have been walking while it
// moved slower than AOT_FIELD_BLOCKED_SPEED (a robot walks at 75 and more).
#define AOT_FIELD_WALKING 0.8
#define AOT_FIELD_BLOCKED_SPEED 30.0
#define AOT_FIELD_HOPS 3
#define AOT_FIELD_AGAIN 15.0
// Places robots walk into again and again.
#define AOT_FIELD_KNOWN_AFTER 2.0
// This long after it was put somewhere a robot must be away from there, and
// this far from where it was stuck; stuck again within it, it came back.
#define AOT_FIELD_WORKED 10.0
#define AOT_FIELD_SAME 192.0
// Where a robot got away is no use to one that walks the other way.
#define AOT_FIELD_KNOWN_AHEAD -0.5
// Giants. A giant wedged between two walls (players' screenshot: a Giant
// Heavy in a gap on pl_upward) jumps and turns while it tries to get out, so
// it seldom passes the walking test above, and it was never shrunk out on the
// map. Shrinking only makes it smaller for a while and moves it nowhere, so a
// giant gets it sooner and on less: it has not got AOT_FIELD_RADIUS away in
// AOT_FIELD_GIANT_AFTER seconds, and walked without moving for this share of
// the time. A giant fighting still moves (a Giant Heavy firing walks at about
// 55); one standing on purpose (capturing a point, deploying) does not walk.
#define AOT_FIELD_GIANT_AFTER 3.0
#define AOT_FIELD_GIANT_WALKING 0.4
// A giant that fights in a doorway (players: "the giant stuck in a certain
// doorway" on ctf_2fort) turns to shoot, so it can walk too little of the time
// for the rule above and stay there a whole wave. A giant that has not got
// AOT_FIELD_RADIUS away in this many seconds, and whose box hits the map a
// step ahead of it the way it walks (else the way it looks), is shrunk too.
#define AOT_FIELD_WEDGED_AFTER 6.0
#define AOT_FIELD_WEDGED_AHEAD 24.0
// Where a robot may be put: this far from it, at most, and in front of it.
#define AOT_FIELD_HOP_NEAR 64.0
#define AOT_FIELD_HOP_FAR 512.0
#define AOT_FIELD_HOP_AHEAD 0.5
// Not higher or lower than a robot can step or drop to on its own.
#define AOT_FIELD_HOP_RISE 72.0
#define AOT_FIELD_HOP_DROP 256.0

float g_NextAotFieldAt;
int g_AotFieldUser[MAXPLAYERS + 1];
float g_AotFieldAnchor[MAXPLAYERS + 1][3];
float g_AotFieldAnchorAt[MAXPLAYERS + 1];
int g_AotFieldTicks[MAXPLAYERS + 1];
int g_AotFieldWalking[MAXPLAYERS + 1];
// The way its input last walked, flat, unit length.
float g_AotFieldHeading[MAXPLAYERS + 1][3];
int g_AotFieldHops[MAXPLAYERS + 1];
// The last try: when, from where to where, when it was put there (0 when it
// was not, or once that is judged), whether that place was a known way, and
// how often it came back to the same place.
float g_AotFieldTriedAt[MAXPLAYERS + 1];
float g_AotFieldFrom[MAXPLAYERS + 1][3];
float g_AotFieldTo[MAXPLAYERS + 1][3];
float g_AotFieldHopAt[MAXPLAYERS + 1];
bool g_AotFieldHopKnown[MAXPLAYERS + 1];
int g_AotFieldBacks[MAXPLAYERS + 1];
// Where robots were put past something on this map (stuck_places.inc).
ArrayList g_AotFieldPlaces;

public void OnPlayerRunCmdPost(int client, int buttons, int impulse, const float vel[3], const float angles[3], int weapon,
    int subtype, int cmdnum, int tickcount, int seed, const int mouse[2])
{
    NoteAotHumanKeys(client, buttons, vel, angles);
    if (!g_AotRuntime || g_AotFieldUser[client] == 0 || !IsFakeClient(client))
    {
        return;
    }
    g_AotFieldTicks[client]++;
    if (FloatAbs(vel[0]) + FloatAbs(vel[1]) < 1.0)
    {
        return;
    }
    float flat[3];
    flat[1] = angles[1];
    float front[3];
    float right[3];
    GetAngleVectors(flat, front, right, NULL_VECTOR);
    float heading[3];
    for (int axis = 0; axis < 2; axis++)
    {
        heading[axis] = front[axis] * vel[0] + right[axis] * vel[1];
    }
    NormalizeVector(heading, heading);
    // Walking but not getting anywhere the way it walks: a robot strafing in
    // a fight or on a capture point walks too, but it moves that way. Its
    // speed alone is not enough on a slope (players: "very inconsistent if
    // slopes are involved"): a giant pushing up ground too steep to stand on,
    // or against a wall on a slope, slides back down or along it at more
    // than AOT_FIELD_BLOCKED_SPEED while it gets nowhere.
    float moving[3];
    GetEntPropVector(client, Prop_Data, "m_vecVelocity", moving);
    if (moving[0] * heading[0] + moving[1] * heading[1] > AOT_FIELD_BLOCKED_SPEED)
    {
        return;
    }
    g_AotFieldWalking[client]++;
    g_AotFieldHeading[client] = heading;
}

// Whether a robot got away from where it stood: across the ground, or up or
// down to another floor. Not a jump, or bobbing up and down a slope it
// slides back on, which 3D distance counted as getting away.
bool HasAotFieldRobotLeft(const float origin[3], const float anchor[3])
{
    return !IsAotPlaceNear(origin, anchor, AOT_FIELD_RADIUS, AOT_FIELD_RISE);
}

void ResetAotField(int client, int userid)
{
    g_AotFieldUser[client] = userid;
    g_AotFieldAnchorAt[client] = 0.0;
    g_AotFieldTicks[client] = 0;
    g_AotFieldWalking[client] = 0;
    g_AotFieldHops[client] = 0;
    g_AotFieldBacks[client] = 0;
    g_AotFieldHopAt[client] = 0.0;
    g_AotFieldHopKnown[client] = false;
}

void AnchorAotField(int client, const float origin[3], float now)
{
    g_AotFieldAnchor[client] = origin;
    g_AotFieldAnchorAt[client] = now;
    g_AotFieldTicks[client] = 0;
    g_AotFieldWalking[client] = 0;
}

// A giant that can still be made smaller (fit.inc).
bool CanAotRobotShrink(int client)
{
    return GetEntPropFloat(client, Prop_Send, "m_flModelScale") > g_AotFitSteps[sizeof(g_AotFitSteps) - 1] + 0.01;
}

// On every map start, and when the robots change sides and walk the other way.
void ForgetAotFieldPlaces()
{
    delete g_AotFieldPlaces;
    delete g_AotStuckPlaces;
}

int FindAotFieldPlace(const float origin[3])
{
    return FindAotPlace(g_AotFieldPlaces, origin, AOT_FIELD_RADIUS, AOT_FIELD_RISE);
}

// How long a robot walks into something before it is helped.
float GetAotFieldWait(int client)
{
    return IsAotPlaceKnown(g_AotFieldPlaces, FindAotFieldPlace(g_AotFieldAnchor[client])) ? AOT_FIELD_KNOWN_AFTER : AOT_FIELD_AFTER;
}

// Whether a robot that has not got away from its anchor is stuck: a giant on
// the giants' rule, any other robot on the walking test.
bool IsAotFieldRobotStuck(int client, float waited)
{
    float ticks = float(g_AotFieldTicks[client]);
    float walking = float(g_AotFieldWalking[client]);
    if (ticks <= 0.0)
    {
        return false;
    }
    if (CanAotRobotShrink(client))
    {
        return waited >= AOT_FIELD_GIANT_AFTER && walking >= AOT_FIELD_GIANT_WALKING * ticks
            || waited >= AOT_FIELD_WEDGED_AFTER && IsAotGiantBlockedAhead(client);
    }
    return walking >= AOT_FIELD_WALKING * ticks && waited >= GetAotFieldWait(client);
}

// Whether a giant's box, lifted a stair step, hits the map AOT_FIELD_WEDGED_AHEAD
// units ahead: the way its input last walked into something, else the way it
// looks. Players and robots do not count, only the map and its doors.
bool IsAotGiantBlockedAhead(int client)
{
    float heading[3];
    heading = g_AotFieldHeading[client];
    if (g_AotFieldWalking[client] == 0 || GetVectorLength(heading) < 0.5)
    {
        float look[3];
        GetClientEyeAngles(client, look);
        look[0] = 0.0;
        look[2] = 0.0;
        GetAngleVectors(look, heading, NULL_VECTOR, NULL_VECTOR);
    }
    float mins[3];
    float maxs[3];
    GetAotRobotBox(GetEntPropFloat(client, Prop_Send, "m_flModelScale"), 0.0, mins, maxs);
    float from[3];
    GetClientAbsOrigin(client, from);
    from[2] += AOT_STAND_STEP;
    maxs[2] -= AOT_STAND_STEP;
    float to[3];
    to[0] = from[0] + heading[0] * AOT_FIELD_WEDGED_AHEAD;
    to[1] = from[1] + heading[1] * AOT_FIELD_WEDGED_AHEAD;
    to[2] = from[2];
    TR_TraceHullFilter(from, to, mins, maxs, MASK_PLAYERSOLID, AotFitTraceFilter, client);
    return TR_DidHit() || TR_StartSolid();
}

// Standing still on purpose, or held where it is by the game.
bool IsAotRobotHeld(int client)
{
    return (GetEntityFlags(client) & (FL_FROZEN | FL_ATCONTROLS)) || g_AotDeployState[client] != AOT_DEPLOY_NONE
        || TF2_IsPlayerInCondition(client, TFCond_Taunting) || TF2_IsPlayerInCondition(client, TFCond_Dazed)
        || TF2_IsPlayerInCondition(client, TFCond_UberchargedHidden);
}

void TickAotFieldRobots()
{
    if (!AotDue(g_NextAotFieldAt, AOT_FIELD_CHECK))
    {
        return;
    }
    float now = GetGameTime();
    bool watch = g_AotRuntime && GameRules_GetRoundState() == RoundState_RoundRunning;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!watch || !IsAotRobot(client))
        {
            g_AotFieldUser[client] = 0;
            continue;
        }
        int userid = GetClientUserId(client);
        if (g_AotFieldUser[client] != userid)
        {
            ResetAotField(client, userid);
        }
        float origin[3];
        GetClientAbsOrigin(client, origin);
        CheckAotFieldHop(client, origin, now);
        // Game time starts again with every map.
        if (g_AotFieldAnchorAt[client] <= 0.0 || g_AotFieldAnchorAt[client] > now || IsAotRobotHeld(client)
            || HasAotFieldRobotLeft(origin, g_AotFieldAnchor[client]))
        {
            AnchorAotField(client, origin, now);
            continue;
        }
        if (!IsAotFieldRobotStuck(client, now - g_AotFieldAnchorAt[client]))
        {
            continue;
        }
        FreeAotFieldRobot(client, origin);
        GetClientAbsOrigin(client, origin);
        AnchorAotField(client, origin, now);
    }
}

void FreeAotFieldRobot(int client, const float origin[3])
{
    // It grows back past this place AOT_FIT_FIELD_REGROWS times a life (fit.inc).
    bool keep = g_AotFitFieldShrinks[client] >= AOT_FIT_FIELD_REGROWS;
    if (ShrinkAotRobot(client, "past something in its way",
        keep ? ", and keeps that size for the rest of this life (one narrow place after another)" : " until it is past there"))
    {
        g_AotFitFieldShrinks[client]++;
        g_AotFitKept[client] = keep;
        g_AotFitHeld[client] = true;
        g_AotFitHold[client] = origin;
        AotTrace("robot_field_shrink", "map=%s client=%d count=%d kept=%d", g_AotMap, client, g_AotFitFieldShrinks[client], keep);
        return;
    }
    float now = GetGameTime();
    if (g_AotFieldHops[client] >= AOT_FIELD_HOPS && now - g_AotFieldTriedAt[client] < AOT_FIELD_AGAIN)
    {
        return;
    }
    // Back where it was helped before: where it was put did not help.
    bool back = g_AotFieldHops[client] > 0 && IsAotPlaceNear(origin, g_AotFieldFrom[client], AOT_FIELD_SAME, AOT_FIELD_RISE);
    if (back && g_AotFieldHopKnown[client])
    {
        ClearAotPlaceWay(g_AotFieldPlaces, FindAotFieldPlace(g_AotFieldFrom[client]));
    }
    g_AotFieldBacks[client] = back ? g_AotFieldBacks[client] + 1 : 0;
    g_AotFieldHops[client]++;
    g_AotFieldTriedAt[client] = now;
    g_AotFieldFrom[client] = origin;
    g_AotFieldHopAt[client] = 0.0;
    g_AotFieldHopKnown[client] = false;
    float to[3];
    char via[8];
    if (!FindAotFieldHop(client, origin, g_AotFieldBacks[client], to, via, sizeof(via)))
    {
        AotTrace("robot_field_stuck", "client=%d hop=%d x=%.0f y=%.0f z=%.0f", client, g_AotFieldHops[client], origin[0], origin[1], origin[2]);
        return;
    }
    float waited = now - g_AotFieldAnchorAt[client];
    TeleportEntity(client, to, NULL_VECTOR, view_as<float>({0.0, 0.0, 0.0}));
    LogMessage("AOT: %N walked into something on %s and did not get past it in %.0f s; moved from %.0f %.0f %.0f to %.0f %.0f %.0f (%s, try %d)", client, g_AotMap,
        waited, origin[0], origin[1], origin[2], to[0], to[1], to[2], via, g_AotFieldHops[client]);
    NoteAotPlace(g_AotFieldPlaces, origin, AOT_FIELD_RADIUS, AOT_FIELD_RISE);
    g_AotFieldTo[client] = to;
    g_AotFieldHopAt[client] = now;
    g_AotFieldHopKnown[client] = StrEqual(via, "known");
    AotTrace("robot_field_hop", "client=%d hop=%d waited=%.1f from=%.0f,%.0f,%.0f to=%.0f,%.0f,%.0f via=%s", client, g_AotFieldHops[client], waited,
        origin[0], origin[1], origin[2], to[0], to[1], to[2], via);
}

// AOT_FIELD_WORKED seconds after a robot was put somewhere: it is away from
// there and from where it was stuck, so the next robots are put there too.
void CheckAotFieldHop(int client, const float origin[3], float now)
{
    if (g_AotFieldHopAt[client] <= 0.0 || now - g_AotFieldHopAt[client] < AOT_FIELD_WORKED)
    {
        return;
    }
    g_AotFieldHopAt[client] = 0.0;
    if (!IsAotPlaceNear(origin, g_AotFieldFrom[client], AOT_FIELD_SAME, AOT_FIELD_RISE)
        && !IsAotPlaceNear(origin, g_AotFieldTo[client], AOT_FIELD_RADIUS, AOT_FIELD_RISE))
    {
        SetAotPlaceWay(g_AotFieldPlaces, FindAotFieldPlace(g_AotFieldFrom[client]), g_AotFieldTo[client]);
    }
}

// Where to put a robot that is stuck at origin:
//   "known"   where a robot stuck here got away from, unless that is behind it;
//   "ahead"   the nearest area of the navigation mesh the way it was walking;
//   "around"  the nearest area on any side with a way to the robots' goal.
// It has room to stand there, and it is not in a spawn room. A robot that came
// back here passes over one more place each time. False when there is none.
bool FindAotFieldHop(int client, const float origin[3], int backs, float destination[3], char[] via, int maxlen)
{
    PrepareAotExits();
    float way[3];
    float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    strcopy(via, maxlen, "known");
    bool known = GetAotPlaceWay(g_AotFieldPlaces, FindAotFieldPlace(origin), way);
    way[2] += 4.0;
    if (known && GetAotFieldAhead(client, origin, way) > AOT_FIELD_KNOWN_AHEAD
        && FindAotRobotStandAt(client, way, scale, 0.0, destination) && !IsAotPlaceTaken(client, destination, scale))
    {
        return true;
    }
    if (!LoadAotExitNav())
    {
        return false;
    }
    strcopy(via, maxlen, "ahead");
    ArrayList places = ListAotFieldPlaces(client, origin, null);
    bool found = PickAotExitPlace(client, places, backs, destination);
    delete places;
    if (found)
    {
        return true;
    }
    ArrayList reach = FindAotExitReach();
    if (reach == null)
    {
        return false;
    }
    strcopy(via, maxlen, "around");
    places = ListAotFieldPlaces(client, origin, reach);
    found = PickAotExitPlace(client, places, backs, destination) || (backs > 0 && PickAotExitPlace(client, places, 0, destination));
    delete places;
    return found;
}

// How much a point is the way the robot was walking: 1 ahead, -1 behind.
float GetAotFieldAhead(int client, const float origin[3], const float point[3])
{
    float way[3];
    SubtractVectors(point, origin, way);
    way[2] = 0.0;
    NormalizeVector(way, way);
    return GetVectorDotProduct(way, g_AotFieldHeading[client]);
}

// The areas near a robot it may be put on: those ahead of it, or, with reach
// (stuck_exits.inc), those on any side with a way to the robots' goal.
ArrayList ListAotFieldPlaces(int client, const float origin[3], ArrayList reach)
{
    ArrayList places = new ArrayList(4);
    float point[3];
    for (int area = 0; area < g_AotExitNav.Length; area++)
    {
        if ((g_AotExitNav.Get(area, NavArea_Flags) & AOT_EXIT_NAV_AVOID) || GetNavFileWidth(g_AotExitNav, area) < AOT_EXIT_NAV_WIDTH)
        {
            continue;
        }
        GetNavFileCenter(g_AotExitNav, area, point);
        float rise = point[2] - origin[2];
        if (rise > AOT_FIELD_HOP_RISE || rise < -AOT_FIELD_HOP_DROP)
        {
            continue;
        }
        float across = SquareRoot(Pow(point[0] - origin[0], 2.0) + Pow(point[1] - origin[1], 2.0));
        if (across < AOT_FIELD_HOP_NEAR || across > AOT_FIELD_HOP_FAR)
        {
            continue;
        }
        if (reach != null ? !reach.Get(area) : GetAotFieldAhead(client, origin, point) < AOT_FIELD_HOP_AHEAD)
        {
            continue;
        }
        PushAotExitPlace(places, origin, point);
    }
    return places;
}
