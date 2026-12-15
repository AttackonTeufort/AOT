// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_TANK_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_TANK_INCLUDED

// The AOT host check: a Tank on each map where the humans defend
// (github.com/AttackonTeufort/AOT/issues/14). Few missions send one in their
// first wave, so this sends its own between waves, before the upgrade check
// loads the mission again (money.inc):
//  - on a payload map the cart is put about halfway along its track first. The
//    Tank must start at the cart, with the share of its health that is the
//    share of the track still ahead, and follow the track;
//  - on every other map AOT must take the Tank out as it spawns.
//   [HOSTCHECK] TANK map=<map> payload=<0|1> ahead=<% of the track ahead of
//               the cart> health=<the Tank's> mission=<before AOT scaled it>
//               start=<units from the cart> moved=<units in TANK_SECONDS>
//               skipped=<0|1 AOT left it out> there=<0|1 after that time>
// Included from aot_host_check.sp.

#define TANK_HEALTH 10000
#define TANK_SECONDS 10.0
#define TANK_MAX_TRACK 1024

// 0 not run, 1 running, 2 done.
int g_TankState;
bool g_TankSkipped;
int g_TankAhead;
int g_TankScaled;
int g_TankMission;
int g_TankSentRef;
float g_TankFromCart;
float g_TankFrom[3];

void ResetTank()
{
    g_TankState = 0;
}

// AOT's traces of a Tank that spawned or was left out (tank_start.inc, tank_live.inc).
void SawTankTrace(const char[] kind, const char[] detail)
{
    if (g_TankState != 1)
    {
        return;
    }
    if (StrEqual(kind, "aot_tank_skip"))
    {
        g_TankSkipped = true;
    }
    else if (StrEqual(kind, "aot_tank_health"))
    {
        int at = StrContains(detail, " health=");
        g_TankScaled = at != -1 ? StringToInt(detail[at + 8]) : 0;
        at = StrContains(detail, " mission=");
        g_TankMission = at != -1 ? StringToInt(detail[at + 9]) : 0;
    }
}

// From LeaveMap: true while the Tank is out; it calls LeaveMap again.
bool StartTank()
{
    if (g_TankState != 0 || HumanSide() == view_as<int>(TFTeam_Blue))
    {
        return g_TankState == 1;
    }
    g_TankState = 1;
    g_TankSkipped = false;
    g_TankScaled = 0;
    g_TankMission = 0;
    g_TankFromCart = 0.0;
    g_TankAhead = MoveCartHalfway();
    // The cart and what rides on it settle first.
    CreateTimer(1.0, Timer_TankSend, _, TIMER_FLAG_NO_MAPCHANGE);
    return true;
}

int FindTankNamed(const char[] classname, const char[] wanted)
{
    char name[128];
    int entity = -1;
    while (wanted[0] != '\0' && (entity = FindEntityByClassname(entity, classname)) != -1)
    {
        GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
        if (StrEqual(name, wanted, false))
        {
            return entity;
        }
    }
    return -1;
}

// The cart the robots push: what BLU's train watcher of this stage watches.
int FindTankCart(char[] start, int maxlen)
{
    char train[128];
    int cart = -1;
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (GetEntProp(watcher, Prop_Data, "m_bDisabled") || (cart != -1 && GetEntProp(watcher, Prop_Send, "m_iTeamNum") != view_as<int>(TFTeam_Blue)))
        {
            continue;
        }
        GetEntPropString(watcher, Prop_Data, "m_iszTrain", train, sizeof(train));
        GetEntPropString(watcher, Prop_Data, "m_iszStartNode", start, maxlen);
        cart = FindTankNamed("func_tracktrain", train);
    }
    return cart;
}

// Puts the cart on the node nearest half of its track. The share of the track
// ahead of it in percent, -1 on a map without a cart.
int MoveCartHalfway()
{
    char start[128];
    int cart = FindTankCart(start, sizeof(start));
    int node = cart != -1 ? FindTankNamed("path_track", start) : -1;
    if (node == -1)
    {
        return -1;
    }
    float run[TANK_MAX_TRACK];
    int nodes[TANK_MAX_TRACK];
    int count;
    float last[3];
    float now[3];
    while (node > MaxClients && count < TANK_MAX_TRACK)
    {
        GetEntPropVector(node, Prop_Data, "m_vecAbsOrigin", now);
        run[count] = count > 0 ? run[count - 1] + GetVectorDistance(last, now) : 0.0;
        nodes[count++] = node;
        last = now;
        node = GetEntPropEnt(node, Prop_Data, "m_pnext");
        for (int seen = 0; seen < count; seen++)
        {
            if (nodes[seen] == node)
            {
                node = -1;
            }
        }
    }
    int half;
    while (half < count - 1 && run[half] < run[count - 1] * 0.5)
    {
        half++;
    }
    char name[128];
    GetEntPropString(nodes[half], Prop_Data, "m_iName", name, sizeof(name));
    SetVariantString(name);
    AcceptEntityInput(cart, "TeleportToPathTrack");
    return run[count - 1] > 0.0 ? RoundToNearest(100.0 * (1.0 - run[half] / run[count - 1])) : 100;
}

public Action Timer_TankSend(Handle timer)
{
    char start[128];
    float cart[3];
    int train = FindTankCart(start, sizeof(start));
    if (train != -1)
    {
        GetEntPropVector(train, Prop_Data, "m_vecAbsOrigin", cart);
    }
    int tank = CreateEntityByName("tank_boss");
    if (tank == -1)
    {
        g_TankState = 2;
        LeaveMap();
        return Plugin_Stop;
    }
    SetEntProp(tank, Prop_Data, "m_iMaxHealth", TANK_HEALTH);
    SetEntProp(tank, Prop_Data, "m_iHealth", TANK_HEALTH);
    g_TankSentRef = EntIndexToEntRef(tank);
    DispatchSpawn(tank);
    if (!g_TankSkipped)
    {
        GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", g_TankFrom);
        g_TankFromCart = train != -1 ? GetVectorDistance(g_TankFrom, cart) : 0.0;
    }
    CreateTimer(TANK_SECONDS, Timer_TankRead, _, TIMER_FLAG_NO_MAPCHANGE);
    return Plugin_Stop;
}

public Action Timer_TankRead(Handle timer)
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    int tank = EntRefToEntIndex(g_TankSentRef);
    bool there = tank > MaxClients && IsValidEntity(tank);
    float moved;
    if (there)
    {
        float now[3];
        GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", now);
        moved = GetVectorDistance(now, g_TankFrom);
    }
    PrintToServer("[HOSTCHECK] TANK map=%s payload=%d ahead=%d health=%d mission=%d start=%.0f moved=%.0f skipped=%d there=%d",
        map, g_TankAhead >= 0, g_TankAhead, g_TankScaled, g_TankMission, g_TankFromCart, moved, g_TankSkipped, there);
    if (there)
    {
        RemoveEntity(tank);
    }
    g_TankState = 2;
    LeaveMap();
    return Plugin_Stop;
}
