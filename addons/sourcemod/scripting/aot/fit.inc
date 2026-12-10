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
// (stuck.inc).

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

void SetAotRobotScale(int client, float scale)
{
    float value[3];
    value[0] = scale;
    SetVariantVector3D(value);
    AcceptEntityInput(client, "SetModelScale");
    if (FloatAbs(GetEntPropFloat(client, Prop_Send, "m_flModelScale") - scale) > 0.01)
    {
        SetEntPropFloat(client, Prop_Send, "m_flModelScale", scale);
    }
}

bool AotFitTraceFilter(int entity, int contentsMask, any self)
{
    return entity != self && (entity < 1 || entity > MaxClients);
}

// Whether a robot of this size has room where it stands, with a margin.
bool HasAotRobotRoom(int client, float scale, float margin)
{
    float origin[3];
    GetClientAbsOrigin(client, origin);
    return HasAotRobotRoomAt(client, origin, scale, margin);
}

// Whether a robot of this size would have room at origin (its feet), with a
// margin. Other players do not count.
bool HasAotRobotRoomAt(int client, const float origin[3], float scale, float margin)
{
    float mins[3];
    float maxs[3];
    mins[0] = -24.0 * scale - margin;
    mins[1] = -24.0 * scale - margin;
    mins[2] = 1.0;
    maxs[0] = 24.0 * scale + margin;
    maxs[1] = 24.0 * scale + margin;
    maxs[2] = 82.0 * scale + margin;
    TR_TraceHullFilter(origin, origin, mins, maxs, MASK_PLAYERSOLID, AotFitTraceFilter, client);
    return !TR_DidHit() && !TR_StartSolid();
}

// Sentry Busters do not wait. TF2 makes a buster blow up where it stands as
// soon as it gets stuck, after about two seconds, so a buster wedged in a
// spawn room door went off there, long before AOT_FIT_AFTER, and hurt nobody.
// A buster is shrunk the moment it is seen in its spawn room and does not grow
// back: grown back in a corridor it could wedge and go off again. Its blast
// does not depend on its size.
bool IsAotSentryBuster(int client)
{
    char model[PLATFORM_MAX_PATH];
    GetClientModel(client, model, sizeof(model));
    return StrContains(model, "bot_sentry_buster", false) != -1;
}

void FitAotSentryBuster(int client)
{
    float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    if (scale <= g_AotFitSteps[0] + 0.01)
    {
        return;
    }
    g_AotFitScale[client] = scale;
    g_AotFitStep[client] = 1;
    g_AotFitRegrown[client] = true;
    SetAotRobotScale(client, g_AotFitSteps[0]);
    AotTrace("buster_fit", "client=%d from=%.2f to=%.2f", client, scale, g_AotFitSteps[0]);
}

void ResetAotFit(int client, int userid)
{
    g_AotFitUser[client] = userid;
    g_AotFitScale[client] = 0.0;
    g_AotFitStep[client] = 0;
    g_AotFitAnchorAt[client] = 0.0;
    g_AotFitOutsideAt[client] = 0.0;
    g_AotFitRegrown[client] = false;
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
            continue;
        }
        int userid = GetClientUserId(client);
        if (g_AotFitUser[client] != userid)
        {
            ResetAotFit(client, userid);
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
            if (g_AotFitOutsideAt[client] <= 0.0)
            {
                g_AotFitOutsideAt[client] = now;
                continue;
            }
            if (now - g_AotFitOutsideAt[client] >= AOT_FIT_REGROW_AFTER && HasAotRobotRoom(client, g_AotFitScale[client], AOT_FIT_MARGIN))
            {
                SetAotRobotScale(client, g_AotFitScale[client]);
                g_AotFitRegrown[client] = true;
                AotTrace("robot_regrow", "client=%d scale=%.2f", client, g_AotFitScale[client]);
            }
            continue;
        }
        g_AotFitOutsideAt[client] = 0.0;
        if (g_AotFitScale[client] <= 0.0 && IsAotSentryBuster(client))
        {
            FitAotSentryBuster(client);
        }
        if (g_AotFitAnchorAt[client] <= 0.0 || GetVectorDistance(origin, g_AotFitAnchor[client]) > AOT_FIT_RADIUS)
        {
            g_AotFitAnchor[client] = origin;
            g_AotFitAnchorAt[client] = now;
            continue;
        }
        if (now - g_AotFitAnchorAt[client] < AOT_FIT_AFTER)
        {
            continue;
        }
        float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
        int step = g_AotFitStep[client];
        while (step < sizeof(g_AotFitSteps) && g_AotFitSteps[step] >= scale - 0.01)
        {
            step++;
        }
        if (step >= sizeof(g_AotFitSteps))
        {
            continue;
        }
        if (g_AotFitScale[client] <= 0.0)
        {
            g_AotFitScale[client] = scale;
        }
        g_AotFitStep[client] = step + 1;
        g_AotFitAnchorAt[client] = now;
        SetAotRobotScale(client, g_AotFitSteps[step]);
        LogMessage("AOT: %N stood still in its spawn room on %s; shrunk from %.2f to %.2f so it fits through the door", client, g_AotMap, scale, g_AotFitSteps[step]);
        AotTrace("robot_fit", "client=%d from=%.2f to=%.2f", client, scale, g_AotFitSteps[step]);
    }
}
