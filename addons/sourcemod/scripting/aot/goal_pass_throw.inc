// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_PASS_THROW_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_PASS_THROW_INCLUDED

// PASS Time (#71): what a robot does with the JACK in its hands.
// A bot's own fighting would fire the PASS gun at its enemies and toss the
// JACK away, and its secondary fire would use the class's special skill, so a
// robot carrier never fires on its own: it carries the JACK to the robots'
// goal (goal_pass.inc puts the marker there). With the robots attacking it
// also plays the JACK the way a player does, through the stock PASS gun:
//   - badly hurt (under 40% health), it passes to a robot in pass range that
//     stands well nearer the goal and in sight: it looks at that robot, which
//     makes the gun lock on, and throws; TF2 homes the pass in;
//   - in range of an open hoop or tower of its team, with a clear arc, it
//     throws the JACK through: the gun throws at the class's own speed and
//     arc (tf_passtime_throwspeed_* and tf_passtime_throwarc_*), so the aim
//     is the arc's angle worked back from those, under sv_gravity.
// A throw is held still for a moment of aim, then the fire button is pressed
// and let go: the gun throws on the release.
// Owned by the PASS Time helper. Included from goal_pass.inc.

#define AOT_PASS_GUN "tf_weapon_passtime_gun"
// How often a carrier looks for a pass or a throw, in seconds.
#define AOT_PASS_PLAN_INTERVAL 0.25
// Ticks the carrier holds its aim before it presses fire, then holds fire.
#define AOT_PASS_AIM_TICKS 20
#define AOT_PASS_FIRE_TICKS 3
// A pass: under this share of its health, to a robot this much nearer the goal.
#define AOT_PASS_HURT 0.4
#define AOT_PASS_GAIN 250.0
// The farthest pass, also when the map allows longer ones.
#define AOT_PASS_RANGE 900.0
// A throw: the goal this near and this far away (level distance).
#define AOT_PASS_THROW_MIN 96.0
#define AOT_PASS_THROW_MAX 640.0
// Pieces the arc is traced in, and how near the goal's middle it may first
// touch something (past that the JACK is in the goal).
#define AOT_PASS_ARC_STEPS 10
#define AOT_PASS_ARC_SLACK 32.0
// A teammate this close to the line of a throw would turn it into a pass.
#define AOT_PASS_LOCK_COS 0.98

// The robot carrying the JACK, 0 when none does.
int g_AotPassCarrier;
int g_AotPassBallRef = INVALID_ENT_REFERENCE;
float g_NextAotPassPlanAt;
// A throw under way: ticks done (0: none), the angles, what it is aimed at
// (a goal, or the robot a pass goes to).
int g_AotPassThrowTicks;
float g_AotPassAim[3];
int g_AotPassAimRef = INVALID_ENT_REFERENCE;
bool g_AotPassAimIsPass;
ConVar g_CvarAotPassSpeed[10];
ConVar g_CvarAotPassArc[10];
ConVar g_CvarAotPassGravity;

char g_AotPassClass[][] = { "", "scout", "sniper", "soldier", "demoman", "medic", "heavy", "pyro", "spy", "engineer" };

// Who carries the JACK, from the ball itself. Every AOT tick and on each
// pass_get and pass_free.
void KeepAotPassCarrier()
{
    int ball = GetAotPassBall(FindAotPassLogic());
    int carrier = GetAotPassCarrier(ball);
    int robot = IsAotRobot(carrier) ? carrier : 0;
    g_AotPassBallRef = ball != -1 ? EntIndexToEntRef(ball) : INVALID_ENT_REFERENCE;
    if (robot != g_AotPassCarrier)
    {
        g_AotPassCarrier = robot;
        g_AotPassThrowTicks = 0;
        g_NextAotPassPlanAt = 0.0;
    }
}

void ResetAotPassThrow()
{
    g_AotPassCarrier = 0;
    g_AotPassBallRef = INVALID_ENT_REFERENCE;
    g_AotPassThrowTicks = 0;
    g_NextAotPassPlanAt = 0.0;
    g_AotPassAimRef = INVALID_ENT_REFERENCE;
}

public Action OnPlayerRunCmd(int client, int &buttons, int &impulse, float vel[3], float angles[3], int &weapon, int &subtype, int &cmdnum,
    int &tickcount, int &seed, int mouse[2])
{
    if (client != g_AotPassCarrier)
    {
        return Plugin_Continue;
    }
    int ball = EntRefToEntIndex(g_AotPassBallRef);
    if (ball == INVALID_ENT_REFERENCE || !IsPlayerAlive(client) || GetEntPropEnt(ball, Prop_Send, "m_hCarrier") != client)
    {
        g_AotPassCarrier = 0;
        g_AotPassThrowTicks = 0;
        return Plugin_Continue;
    }
    buttons &= ~(IN_ATTACK | IN_ATTACK2);
    if (g_AotPassThrowTicks == 0 && !PlanAotPassThrow(client))
    {
        return Plugin_Changed;
    }
    StepAotPassThrow(client, buttons, vel, angles);
    return Plugin_Changed;
}

// One tick of a throw: aim, press fire, let go.
void StepAotPassThrow(int client, int &buttons, float vel[3], float angles[3])
{
    int target = EntRefToEntIndex(g_AotPassAimRef);
    if (target == INVALID_ENT_REFERENCE || (g_AotPassAimIsPass && !IsAotRobot(target)))
    {
        g_AotPassThrowTicks = 0;
        return;
    }
    g_AotPassThrowTicks++;
    if (g_AotPassAimIsPass)
    {
        float eye[3];
        float center[3];
        GetClientEyePosition(client, eye);
        GetAotEntityCenter(target, center);
        AimAotPassAt(eye, center, g_AotPassAim);
    }
    angles[0] = g_AotPassAim[0];
    angles[1] = g_AotPassAim[1];
    angles[2] = g_AotPassAim[2];
    vel[0] = 0.0;
    vel[1] = 0.0;
    vel[2] = 0.0;
    buttons &= ~(IN_JUMP | IN_DUCK | IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT);
    if (g_AotPassThrowTicks > AOT_PASS_AIM_TICKS + AOT_PASS_FIRE_TICKS)
    {
        // Fire let go: the gun throws.
        g_AotPassThrowTicks = 0;
        g_NextAotPassPlanAt = GetGameTime() + 2.0;
    }
    else if (g_AotPassThrowTicks > AOT_PASS_AIM_TICKS)
    {
        buttons |= IN_ATTACK;
    }
}

// Starts a pass or a throw when one is on. False when not.
bool PlanAotPassThrow(int client)
{
    if (!AotDue(g_NextAotPassPlanAt, AOT_PASS_PLAN_INTERVAL) || IsAotBluAttack() || GetAotRobotTeam() != GetAotAttackSide() || !IsAotWaveRunning()
        || !(GetEntityFlags(client) & FL_ONGROUND))
    {
        return false;
    }
    int gun = GetEntPropEnt(client, Prop_Send, "m_hActiveWeapon");
    char classname[32];
    if (gun == -1 || !GetEntityClassname(gun, classname, sizeof(classname)) || !StrEqual(classname, AOT_PASS_GUN)
        || GetEntPropFloat(gun, Prop_Send, "m_flNextPrimaryAttack") > GetGameTime())
    {
        return false;
    }
    float origin[3];
    float center[3];
    GetClientAbsOrigin(client, origin);
    int team = GetClientTeam(client);
    int goal = FindAotPassScoreGoal(team, origin, center);
    if (goal == -1)
    {
        return false;
    }
    return PlanAotPassToTeammate(client, center) || PlanAotPassShot(client, team);
}

// Hurt: a pass to a robot well nearer the goal, in range and in sight.
bool PlanAotPassToTeammate(int client, const float goal[3])
{
    int manager = GetPlayerResourceEntity();
    int health = GetClientHealth(client);
    int most = manager != -1 ? GetEntProp(manager, Prop_Send, "m_iMaxHealth", _, client) : 0;
    if (most <= 0 || float(health) >= float(most) * AOT_PASS_HURT)
    {
        return false;
    }
    float eye[3];
    float origin[3];
    float center[3];
    GetClientEyePosition(client, eye);
    GetClientAbsOrigin(client, origin);
    float range = GetAotPassRange();
    float own = GetVectorDistance(origin, goal);
    int best = 0;
    float bestGap;
    for (int mate = 1; mate <= MaxClients; mate++)
    {
        if (mate == client || !IsAotRobot(mate) || TF2_IsPlayerInCondition(mate, TFCond_Ubercharged) || TF2_IsPlayerInCondition(mate, TFCond_Cloaked)
            || TF2_IsPlayerInCondition(mate, TFCond_Disguised))
        {
            continue;
        }
        GetAotEntityCenter(mate, center);
        float gap = GetVectorDistance(center, goal);
        if (GetVectorDistance(eye, center) > range || gap > own - AOT_PASS_GAIN || (best != 0 && gap >= bestGap))
        {
            continue;
        }
        TR_TraceRayFilter(eye, center, MASK_SHOT, RayType_EndPoint, Filter_AotPassSight, client);
        if (TR_DidHit() && TR_GetEntityIndex() != mate)
        {
            continue;
        }
        best = mate;
        bestGap = gap;
    }
    if (best == 0)
    {
        return false;
    }
    GetAotEntityCenter(best, center);
    AimAotPassAt(eye, center, g_AotPassAim);
    StartAotPassThrow(best, true);
    AotTrace("aot_pass_pass", "client=%d to=%d health=%d max=%d gain=%.0f", client, best, health, most, own - bestGap);
    return true;
}

// In range of an open hoop or tower: a throw through it, when the arc is clear.
bool PlanAotPassShot(int client, int team)
{
    TFClassType playerClass = TF2_GetPlayerClass(client);
    if (playerClass <= TFClass_Unknown || view_as<int>(playerClass) >= sizeof(g_AotPassClass))
    {
        return false;
    }
    float speed;
    float arc;
    GetAotPassThrowParams(playerClass, speed, arc);
    float gravity = GetAotPassGravity();
    float eye[3];
    float center[3];
    GetClientEyePosition(client, eye);
    int goal = -1;
    while ((goal = FindEntityByClassname(goal, "func_passtime_goal")) != -1)
    {
        if (!IsAotPassGoalOpen(goal, team) || IsAotPassEndZone(goal))
        {
            continue;
        }
        GetAotEntityCenter(goal, center);
        float dx = SquareRoot((center[0] - eye[0]) * (center[0] - eye[0]) + (center[1] - eye[1]) * (center[1] - eye[1]));
        float dz = center[2] - eye[2];
        if (dx < AOT_PASS_THROW_MIN || dx > AOT_PASS_THROW_MAX)
        {
            continue;
        }
        // The low arc through the goal's middle: tan = (v² - √(v⁴ - g(g·x² + 2·z·v²))) / (g·x).
        float v2 = speed * speed;
        float room = v2 * v2 - gravity * (gravity * dx * dx + 2.0 * dz * v2);
        if (room < 0.0)
        {
            continue;
        }
        float theta = ArcTangent((v2 - SquareRoot(room)) / (gravity * dx));
        float yaw = ArcTangent2(center[1] - eye[1], center[0] - eye[0]);
        if (!IsAotPassArcClear(client, eye, center, speed, theta, yaw, gravity))
        {
            continue;
        }
        // The gun lifts the look toward straight up by arc and keeps the
        // speed: the look that gives this launch angle.
        float lift = arc * Sine(theta) + SquareRoot(arc * arc * Sine(theta) * Sine(theta) + 1.0 - 2.0 * arc);
        float pitch = -RadToDeg(ArcTangent2(lift * Sine(theta) - arc, lift * Cosine(theta)));
        g_AotPassAim[0] = pitch;
        g_AotPassAim[1] = RadToDeg(yaw);
        g_AotPassAim[2] = 0.0;
        if (IsAotPassLockNear(client, eye, g_AotPassAim))
        {
            continue;
        }
        StartAotPassThrow(goal, false);
        AotTrace("aot_pass_throw", "client=%d goal=%d dist=%.0f rise=%.0f pitch=%.1f class=%s", client, goal, dx, dz, pitch, g_AotPassClass[view_as<int>(playerClass)]);
        return true;
    }
    return false;
}

void StartAotPassThrow(int target, bool pass)
{
    g_AotPassAimRef = EntIndexToEntRef(target);
    g_AotPassAimIsPass = pass;
    g_AotPassThrowTicks = 1;
}

// The JACK's flight to target, traced in pieces: true when it touches nothing
// on the way (a touch before the goal makes TF2 not count a thrown score).
bool IsAotPassArcClear(int client, const float eye[3], const float target[3], float speed, float theta, float yaw, float gravity)
{
    float level = speed * Cosine(theta);
    float rise = speed * Sine(theta);
    float dx = SquareRoot((target[0] - eye[0]) * (target[0] - eye[0]) + (target[1] - eye[1]) * (target[1] - eye[1]));
    float flight = dx / level;
    float mins[3] = { -8.0, -8.0, -8.0 };
    float maxs[3] = { 8.0, 8.0, 8.0 };
    float from[3];
    float to[3];
    from = eye;
    for (int step = 1; step <= AOT_PASS_ARC_STEPS; step++)
    {
        float t = flight * float(step) / float(AOT_PASS_ARC_STEPS);
        to[0] = eye[0] + Cosine(yaw) * level * t;
        to[1] = eye[1] + Sine(yaw) * level * t;
        to[2] = eye[2] + rise * t - 0.5 * gravity * t * t;
        TR_TraceHullFilter(from, to, mins, maxs, MASK_SOLID, Filter_AotPassArc, client);
        if (TR_DidHit())
        {
            float hit[3];
            TR_GetEndPosition(hit);
            return GetVectorDistance(hit, target) <= AOT_PASS_ARC_SLACK;
        }
        from = to;
    }
    return true;
}

// A robot near the line of the look, which the gun would lock on to.
bool IsAotPassLockNear(int client, const float eye[3], const float aim[3])
{
    float forward[3];
    float toward[3];
    float center[3];
    GetAngleVectors(aim, forward, NULL_VECTOR, NULL_VECTOR);
    float range = GetAotPassRange();
    for (int mate = 1; mate <= MaxClients; mate++)
    {
        if (mate == client || !IsAotClient(mate) || !IsPlayerAlive(mate) || GetClientTeam(mate) != GetClientTeam(client))
        {
            continue;
        }
        GetAotEntityCenter(mate, center);
        MakeVectorFromPoints(eye, center, toward);
        if (GetVectorLength(toward) <= range && NormalizeVector(toward, toward) > 0.0 && GetVectorDotProduct(forward, toward) > AOT_PASS_LOCK_COS)
        {
            return true;
        }
    }
    return false;
}

void AimAotPassAt(const float eye[3], const float target[3], float aim[3])
{
    float toward[3];
    MakeVectorFromPoints(eye, target, toward);
    GetVectorAngles(toward, aim);
    aim[2] = 0.0;
}

// The map's pass range (none set is no limit), at most AOT_PASS_RANGE.
float GetAotPassRange()
{
    int logic = FindAotPassLogic();
    float range = logic != -1 ? GetEntPropFloat(logic, Prop_Send, "m_flMaxPassRange") : 0.0;
    return range > 0.0 && range < AOT_PASS_RANGE ? range : AOT_PASS_RANGE;
}

void GetAotPassThrowParams(TFClassType playerClass, float &speed, float &arc)
{
    int index = view_as<int>(playerClass);
    if (g_CvarAotPassSpeed[index] == null)
    {
        char name[48];
        FormatEx(name, sizeof(name), "tf_passtime_throwspeed_%s", g_AotPassClass[index]);
        g_CvarAotPassSpeed[index] = FindConVar(name);
        FormatEx(name, sizeof(name), "tf_passtime_throwarc_%s", g_AotPassClass[index]);
        g_CvarAotPassArc[index] = FindConVar(name);
    }
    // TF2's own numbers when a game has no such cvar.
    speed = g_CvarAotPassSpeed[index] != null ? g_CvarAotPassSpeed[index].FloatValue : 1000.0;
    arc = g_CvarAotPassArc[index] != null ? g_CvarAotPassArc[index].FloatValue : 0.3;
}

float GetAotPassGravity()
{
    if (g_CvarAotPassGravity == null)
    {
        g_CvarAotPassGravity = FindConVar("sv_gravity");
    }
    float gravity = g_CvarAotPassGravity != null ? g_CvarAotPassGravity.FloatValue : 800.0;
    return gravity > 0.0 ? gravity : 800.0;
}

public bool Filter_AotPassArc(int entity, int contentsMask, any client)
{
    return entity < 1 || entity > MaxClients;
}

public bool Filter_AotPassSight(int entity, int contentsMask, any client)
{
    return entity != client;
}
