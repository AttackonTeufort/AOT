// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The Tank cart test's watch over the cart that is shown again.
// Included from tests/aot_tank_cart_test.sp.

bool g_Measured;
bool g_Left;
bool g_Turned;
bool g_Told;
float g_MovedAt;
float g_LastMovedAt;
float g_LastPlace[3];
float g_ShownProgress;
// When somebody was last at a cart that should roll back, and how often.
float g_ClearedAt;
int g_Cleared;
// TF2 turns a train by the track ahead, and one that rolls back by the track
// behind it: at a node its slope or its bend differs by itself.
#define TURN_MOST 12.0
#define TURN_BACK_MOST 45.0

// In AOT's trace: the cart is solid again, the players in it are not free yet.
void CartShown()
{
    g_Measured = false;
    g_Left = false;
    g_Turned = false;
    g_Told = false;
    g_MovedAt = 0.0;
    g_LastMovedAt = 0.0;
    g_ClearedAt = 0.0;
    g_Cleared = 0;
    int cart = RobotCart();
    int standIn = GetClientOfUserId(g_StandIn);
    if (cart != -1 && standIn > 0 && IsPlayerAlive(standIn))
    {
        float place[3];
        GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", place);
        place[2] += 4.0;
        TeleportEntity(standIn, place, NULL_VECTOR, NULL_VECTOR);
    }
    SetPhase(PHASE_SHOWN);
}

Action WatchCart(int tank, float passed)
{
    int cart = RobotCart();
    int standIn = GetClientOfUserId(g_StandIn);
    if (cart == -1 || standIn <= 0)
    {
        return Finish("no cart to watch");
    }
    float place[3];
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", place);
    if (!g_Measured)
    {
        static const char names[][] = { "A push", "B soon", "C own" };
        g_Measured = true;
        Measure(names[g_Case], false);
        g_ShownProgress = Progress();
        g_LastPlace = place;
        float at[3];
        GetEntPropVector(standIn, Prop_Data, "m_vecAbsOrigin", at);
        bool inside = IsInside(standIn);
        int watcher = RobotWatcher();
        PrintToServer("[TANKCART] SHOWN case=%d inside=%d stand_in_moved=%.0f recede=%d waiting=%d", g_Case, inside, GetVectorDistance(at, place),
            GetEntProp(watcher, Prop_Data, "m_bTrainCanRecede"), HasEntProp(watcher, Prop_Data, "m_bWaitingToRecede") ? GetEntProp(watcher, Prop_Data, "m_bWaitingToRecede") : -1);
        if (inside)
        {
            Fail("stuck");
        }
        return Plugin_Continue;
    }
    if (!g_Left && passed >= 1.0)
    {
        // A human at the cart keeps robots from pushing it.
        g_Left = true;
        TF2_RespawnPlayer(standIn);
        if (FloatAbs(Progress() - g_ShownProgress) > 0.02 && g_MovedAt == 0.0)
        {
            PrintToServer("[TANKCART] the bar went from %.3f to %.3f with the cart at rest", g_ShownProgress, Progress());
            Fail("bar");
        }
    }
    float moved = GetVectorDistance(place, g_ShownAt);
    if (GetVectorDistance(place, g_LastPlace) > 0.5)
    {
        g_LastMovedAt = passed;
        if (g_MovedAt == 0.0)
        {
            g_MovedAt = passed;
            PrintToServer("[TANKCART] MOVES case=%d after=%.1f told=%d speed=%.0f", g_Case, passed, g_Told, GetEntPropFloat(cart, Prop_Data, "m_flSpeed"));
        }
    }
    g_LastPlace = place;
    if (!g_Turned && moved >= 6.0)
    {
        // TF2 turned it by itself now.
        g_Turned = true;
        float now[3];
        float before[3];
        float angles[3];
        GetEntPropVector(cart, Prop_Data, "m_angAbsRotation", angles);
        GetAngleVectors(angles, now, NULL_VECTOR, NULL_VECTOR);
        GetAngleVectors(g_ShownAngles, before, NULL_VECTOR, NULL_VECTOR);
        float turned = Between(now, before);
        PrintToServer("[TANKCART] FACES case=%d shown_pitch=%.0f shown_yaw=%.0f moving_pitch=%.0f moving_yaw=%.0f turned=%.1f progress=%.3f",
            g_Case, Turn(g_ShownAngles[0]), Turn(g_ShownAngles[1]), Turn(angles[0]), Turn(angles[1]), turned, Progress());
        if (turned > (GetEntPropFloat(cart, Prop_Data, "m_flSpeed") < 0.0 ? TURN_BACK_MOST : TURN_MOST))
        {
            Fail("turned");
        }
    }
    if (g_Case == CASE_PUSH && passed >= PUSH_AFTER && moved < 60.0)
    {
        Push(cart, passed);
    }
    if (g_Case == CASE_OWN)
    {
        return WatchRoll(cart, passed);
    }
    if (tank != -1)
    {
        // The next Tank is out.
        bool wentOn = Progress() > g_ShownProgress;
        PrintToServer("[TANKCART] END case=%d moved=%.0f progress=%.3f->%.3f told=%d", g_Case, moved, g_ShownProgress, Progress(), g_Told);
        if (g_MovedAt == 0.0)
        {
            Fail(g_Case == CASE_PUSH ? "not_pushed" : "no_roll_back");
        }
        else if (wentOn != (g_Case == CASE_PUSH))
        {
            Fail("wrong_way");
        }
        g_Case++;
        TankCame(tank);
    }
    return Plugin_Continue;
}

// Whoever stands at the cart keeps it from rolling back: back to their spawn.
void ClearCart(int cart, float passed)
{
    float place[3];
    float at[3];
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", place);
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        GetEntPropVector(client, Prop_Data, "m_vecAbsOrigin", at);
        if (GetVectorDistance(at, place) < 250.0)
        {
            TF2_RespawnPlayer(client);
            g_ClearedAt = passed;
            g_Cleared++;
        }
    }
}

// The last Tank's cart: when it starts to roll back, and where it stops.
Action WatchRoll(int cart, float passed)
{
    if (g_MovedAt == 0.0)
    {
        ClearCart(cart, passed);
    }
    bool rests = g_MovedAt > 0.0 && passed - g_LastMovedAt >= 4.0;
    if (!rests && passed < ROLL_MOST)
    {
        return Plugin_Continue;
    }
    float place[3];
    float point[3];
    float nearest = -1.0;
    int owner = 0;
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", place);
    int control = -1;
    while ((control = FindEntityByClassname(control, "team_control_point")) != -1)
    {
        GetEntPropVector(control, Prop_Data, "m_vecAbsOrigin", point);
        float far = GetVectorDistance(point, place);
        if (nearest < 0.0 || far < nearest)
        {
            nearest = far;
            owner = GetEntProp(control, Prop_Send, "m_iTeamNum");
        }
    }
    PrintToServer("[TANKCART] REST case=%d map_time=%d rolled_after=%.1f cleared=%d last=%.1f rests=%d at_progress=%.3f from=%.3f point_far=%.0f point_owner=%d robots=%d speed=%.0f",
        g_Case, g_RecedeTime, g_MovedAt, g_Cleared, g_ClearedAt, rests, Progress(), g_ShownProgress, nearest, owner, RobotSide(), GetEntPropFloat(cart, Prop_Data, "m_flSpeed"));
    if (g_MovedAt == 0.0)
    {
        int watcher = RobotWatcher();
        PrintToServer("[TANKCART] STANDS watcher_moves_cart=%d can_recede=%d cappers=%d level=%d recede_time=%.1f now=%.1f overtime=%d",
            HasEntProp(watcher, Prop_Data, "m_bHandleTrainMovement") ? GetEntProp(watcher, Prop_Data, "m_bHandleTrainMovement") : -1, GetEntProp(watcher, Prop_Data, "m_bTrainCanRecede"),
            GetEntProp(watcher, Prop_Send, "m_nNumCappers"), GetEntProp(watcher, Prop_Send, "m_iTrainSpeedLevel"), GetEntPropFloat(watcher, Prop_Send, "m_flRecedeTime"), GetGameTime(), GameRules_GetProp("m_bInOvertime"));
        Fail("no_roll_back");
    }
    else if (g_MovedAt < RecedeTime() - 5.0 || g_MovedAt > g_ClearedAt + RecedeTime() + 5.0)
    {
        Fail("roll_back_time");
    }
    g_Case = CASE_RESTART;
    JumpToWave();
    SetPhase(PHASE_TANK);
    return Plugin_Continue;
}

// The map's own seconds, or TF2's where it names none.
float RecedeTime()
{
    ConVar own = FindConVar("tf_escort_recede_time");
    return g_RecedeTime > 0 ? float(g_RecedeTime) : (own != null ? own.FloatValue : 30.0);
}

// The robot stands beside the cart. When it does not count as a pusher, TF2 is
// told that there is one.
void Push(int cart, float passed)
{
    if (g_MovedAt == 0.0 && passed >= PUSH_TELL && !g_Told)
    {
        g_Told = true;
        SetVariantInt(1);
        AcceptEntityInput(RobotWatcher(), "SetNumTrainCappers");
    }
    int robot = GetClientOfUserId(g_Pusher);
    if (robot <= 0 || !IsRobot(robot))
    {
        return;
    }
    static const float beside[][] = { { 0.0, 80.0 }, { 0.0, -80.0 }, { -100.0, 0.0 }, { 100.0, 0.0 } };
    float place[3];
    float angles[3];
    float ahead[3];
    float right[3];
    float at[3];
    float spot[3];
    float mins[3];
    float maxs[3];
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", place);
    GetEntPropVector(cart, Prop_Data, "m_angAbsRotation", angles);
    GetAngleVectors(angles, ahead, right, NULL_VECTOR);
    GetEntPropVector(robot, Prop_Data, "m_vecAbsOrigin", at);
    if (GetVectorDistance(at, place) < 130.0)
    {
        return;
    }
    GetEntPropVector(robot, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(robot, Prop_Send, "m_vecMaxs", maxs);
    for (int way = 0; way < sizeof(beside); way++)
    {
        for (int axis = 0; axis < 3; axis++)
        {
            spot[axis] = place[axis] + ahead[axis] * beside[way][0] + right[axis] * beside[way][1];
        }
        spot[2] += 30.0;
        TR_TraceHullFilter(spot, spot, mins, maxs, MASK_PLAYERSOLID, FilterOthers, robot);
        if (!TR_DidHit())
        {
            TeleportEntity(robot, spot, NULL_VECTOR, NULL_VECTOR);
            return;
        }
    }
}

public bool FilterOthers(int entity, int contentsMask, int client)
{
    return entity != client;
}
