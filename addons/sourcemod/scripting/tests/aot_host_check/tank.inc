// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_TANK_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_TANK_INCLUDED

// The AOT host check: a Tank on each map where the humans defend
// (github.com/AttackonTeufort/AOT/issues/14). Only on a server started with
// -aot_host_check_tanks (host-check.ts does that when AOT_CHECK_TANKS is set):
// it takes a minute or two. Few missions send a Tank in their first wave, so
// this loads one that has a Tank in wave TANK_WAVE, jumps to that wave as an
// admin would, starts it and kills the robots before the Tank:
//  - on a payload map the cart is put about halfway along its track first. The
//    Tank must start at the cart, with the share of its health that is the
//    share of the track still ahead, and follow the track;
//  - on every other map the mission must come without its Tanks: the wave
//    panel shows none, and none comes in the first TANK_SECONDS of the wave.
//   [HOSTCHECK] TANK map=<map> payload=<0|1> ahead=<% of the track ahead of
//               the cart> health=<the Tank's> mission=<before AOT scaled it>
//               start=<units from the cart> moved=<units in TANK_SECONDS>
//               skipped=<0|1 AOT left it out> there=<0|1 after that time>
//               panel=<Tank icons in the wave panel>
// Once the Tank is out the server is made x1000 for the rest of the watch
// (aot_tank_server_scale 11, then back to 0), and a few seconds later the
// stand-in joins its foes as a human (aot_test_human on RED): AOT must scale
// the Tank it has mid-wave each time, keeping its share of health
// (aot_tank_scale traces, tank_scale.inc).
// Included from aot_host_check.sp.

#include "tank_size.inc"
#include "boss.inc"

#define TANK_MISSION "int_stardust_crusade"
#define TANK_WAVE 2
#define TANK_SECONDS 10.0
// Seconds for the mission to load, then for the wave to start and the Tank to come.
#define TANK_LOAD 8
#define TANK_WAIT_MOST 150
#define TANK_MAX_TRACK 1024

// 0 not run, 1 running, 2 done.
int g_TankState;
int g_TankTicks;
char g_TankOwnMission[AOT_MAX_MISSION];
bool g_TankSkipped;
int g_TankPanel;
int g_TankRunning;
int g_TankAhead;
int g_TankScaled;
int g_TankMission;
int g_TankSentRef;
float g_TankFromCart;
float g_TankFrom[3];

void ResetTank()
{
    g_TankState = 0;
    ResetBoss();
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
        TankCame(-1);
    }
    else if (StrEqual(kind, "aot_tank_health"))
    {
        int at = StrContains(detail, " health=");
        g_TankScaled = at != -1 ? StringToInt(detail[at + 8]) : 0;
        at = StrContains(detail, " mission=");
        g_TankMission = at != -1 ? StringToInt(detail[at + 9]) : 0;
        TankCame(FindEntityByClassname(-1, "tank_boss"));
    }
}

// From LeaveMap: true while the Tank is out; it calls LeaveMap again.
bool StartTank()
{
    if (g_TankState != 0 || HumanSide() == view_as<int>(TFTeam_Blue) || !FindCommandLineParam("-aot_host_check_tanks"))
    {
        return g_TankState == 1;
    }
    g_TankState = 2;
    if (StandIn() <= 0 || !AOT_GetMission(g_TankOwnMission, sizeof(g_TankOwnMission)) || !AOT_LoadMission(TANK_MISSION))
    {
        return false;
    }
    g_TankState = 1;
    g_TankTicks = 0;
    g_TankSentRef = INVALID_ENT_REFERENCE;
    g_TankSkipped = false;
    g_TankPanel = -1;
    g_TankRunning = 0;
    g_TankScaled = 0;
    g_TankMission = 0;
    g_TankFromCart = 0.0;
    g_TankAhead = -1;
    CreateTimer(1.0, Timer_Tank, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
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
char g_TankGoal[128];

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
        GetEntPropString(watcher, Prop_Data, "m_iszGoalNode", g_TankGoal, sizeof(g_TankGoal));
        cart = FindTankNamed("func_tracktrain*", train);
    }
    return cart;
}

// Puts the cart on the node nearest half of its stage's track, which ends at
// the watcher's goal: on pl_goldrush the path runs on through all three stages. The share of the track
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
    char name[128];
    while (node != -1 && count < TANK_MAX_TRACK)
    {
        GetEntPropVector(node, Prop_Data, "m_vecAbsOrigin", now);
        run[count] = count > 0 ? run[count - 1] + GetVectorDistance(last, now) : 0.0;
        nodes[count++] = node;
        last = now;
        GetEntPropString(node, Prop_Data, "m_iName", name, sizeof(name));
        if (g_TankGoal[0] != '\0' && StrEqual(name, g_TankGoal, false))
        {
            break;
        }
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
    GetEntPropString(nodes[half], Prop_Data, "m_iName", name, sizeof(name));
    SetVariantString(name);
    AcceptEntityInput(cart, "TeleportToPathTrack");
    return run[count - 1] > 0.0 ? RoundToNearest(100.0 * (1.0 - run[half] / run[count - 1])) : 100;
}

// Each second until the Tank came or was left out.
public Action Timer_Tank(Handle timer)
{
    int standIn = StandIn();
    g_TankTicks++;
    if (standIn <= 0 || g_TankTicks > TANK_WAIT_MOST)
    {
        ReportTank(false, 0.0);
        return Plugin_Stop;
    }
    if (g_TankSkipped || g_TankSentRef != INVALID_ENT_REFERENCE)
    {
        if (!g_TankSkipped)
        {
            // AOT rescales the Tank when the server turns x1000, then when a human joins.
            CreateTimer(2.0, Timer_TankX1000, _, TIMER_FLAG_NO_MAPCHANGE);
            CreateTimer(5.0, Timer_TankJoin, _, TIMER_FLAG_NO_MAPCHANGE);
        }
        CreateTimer(TANK_SECONDS, Timer_TankRead, _, TIMER_FLAG_NO_MAPCHANGE);
        return Plugin_Stop;
    }
    if (g_TankTicks < TANK_LOAD)
    {
        return Plugin_Continue;
    }
    if (g_TankTicks == TANK_LOAD)
    {
        int flags = GetCommandFlags("tf_mvm_jump_to_wave");
        SetCommandFlags("tf_mvm_jump_to_wave", flags & ~FCVAR_CHEAT);
        ServerCommand("tf_mvm_jump_to_wave %d", TANK_WAVE);
        ServerExecute();
        SetCommandFlags("tf_mvm_jump_to_wave", flags);
        return Plugin_Continue;
    }
    if (g_TankTicks > TANK_LOAD + 1)
    {
        // The wave panel, once TF2 set it up for the wave.
        int panel = CountPanelTanks();
        g_TankPanel = panel > g_TankPanel ? panel : g_TankPanel;
    }
    if (IsBetweenWaves())
    {
        if (g_TankTicks % 5 == 1)
        {
            StandInAlive();
            FakeClientCommand(standIn, "tournament_player_readystate 1");
        }
        return Plugin_Continue;
    }
    if (g_TankAhead == -1)
    {
        g_TankAhead = MoveCartHalfway();
    }
    // No cart: no Tank may come in the wave's first seconds.
    if (g_TankAhead == -1 && ++g_TankRunning > RoundToCeil(TANK_SECONDS))
    {
        ReportTank(false, 0.0);
        return Plugin_Stop;
    }
    if (g_TankTicks % 15 == 0)
    {
        PrintTankWait();
    }
    KillRobots(standIn);
    return Plugin_Continue;
}

void SetTankCvar(const char[] name, int value)
{
    ConVar cvar = FindConVar(name);
    if (cvar != null)
    {
        cvar.Flags &= ~FCVAR_CHEAT;
        cvar.SetInt(value);
    }
}

// While no Tank has come: the robots there are, and where they can spawn. Past
// the usual wait, TF2 also says why it spawns none (tf_populator_debug).
//   [HOSTCHECK] TANK-WAIT t=<seconds> alive=<robots alive> dead=<robots dead>
//               parked=<AOT's bots on no team> spawns=<points on of those of the robots' team>
void PrintTankWait()
{
    if (g_TankTicks == 60)
    {
        SetTankCvar("developer", 1);
        SetTankCvar("tf_populator_debug", 1);
        SetTankCvar("tf_debug_placement_failure", 1);
    }
    int alive;
    int dead;
    int parked;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || !AOT_IsMissionBot(client))
        {
            continue;
        }
        if (GetClientTeam(client) != RobotSide())
        {
            parked++;
        }
        else if (IsPlayerAlive(client))
        {
            alive++;
        }
        else
        {
            dead++;
        }
    }
    int on;
    int all;
    int spawn = -1;
    while ((spawn = FindEntityByClassname(spawn, "info_player_teamspawn")) != -1)
    {
        if (GetEntProp(spawn, Prop_Data, "m_iTeamNum") == RobotSide())
        {
            all++;
            on += GetEntProp(spawn, Prop_Data, "m_bDisabled") ? 0 : 1;
        }
    }
    PrintToServer("[HOSTCHECK] TANK-WAIT t=%d round_state=%d alive=%d dead=%d parked=%d killed=%d spawns=%d/%d", g_TankTicks, GameRules_GetRoundState(), alive, dead, parked, g_Killed, on, all);
}

// Tank icons in the wave panel.
int CountPanelTanks()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (resource == -1)
    {
        return 0;
    }
    char icon[64];
    int count;
    for (int slot = 0; slot < 24; slot++)
    {
        GetEntPropString(resource, Prop_Send, slot < 12 ? "m_iszMannVsMachineWaveClassNames" : "m_iszMannVsMachineWaveClassNames2", icon, sizeof(icon), slot % 12);
        count += StrContains(icon, "tank", false) != -1 ? 1 : 0;
    }
    return count;
}

// AOT placed the wave's first Tank, or took it out (-1).
void TankCame(int tank)
{
    if (tank == -1 || g_TankSentRef != INVALID_ENT_REFERENCE)
    {
        return;
    }
    g_TankSentRef = EntIndexToEntRef(tank);
    char start[128];
    int train = FindTankCart(start, sizeof(start));
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", g_TankFrom);
    if (train != -1)
    {
        float cart[3];
        GetEntPropVector(train, Prop_Data, "m_vecAbsOrigin", cart);
        g_TankFromCart = GetVectorDistance(g_TankFrom, cart);
    }
}

public Action Timer_TankRead(Handle timer)
{
    int tank = g_TankSentRef != INVALID_ENT_REFERENCE ? EntRefToEntIndex(g_TankSentRef) : -1;
    bool there = tank > MaxClients && IsValidEntity(tank);
    float moved;
    if (there)
    {
        float now[3];
        GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", now);
        moved = GetVectorDistance(now, g_TankFrom);
    }
    if (there)
    {
        PrintTankSize(tank, "spawn");
    }
    ReportTank(there, moved);
    return Plugin_Stop;
}

public Action Timer_TankX1000(Handle timer)
{
    SetTankServerScale(11);
    return Plugin_Stop;
}

public Action Timer_TankJoin(Handle timer)
{
    SetStandInHuman(true);
    return Plugin_Stop;
}

void SetTankServerScale(int value)
{
    ConVar cvar = FindConVar("aot_tank_server_scale");
    if (cvar != null)
    {
        cvar.SetInt(value);
    }
}

// On RED the stand-in counts as one of the Tank's human foes while it is marked.
void SetStandInHuman(bool human)
{
    if (g_StandIn != 0 && HumanSide() != view_as<int>(TFTeam_Blue))
    {
        ServerCommand("aot_test_human #%d %d", g_StandIn, human ? 1 : 0);
        ServerExecute();
    }
}

// The line, then the map's own mission again.
void ReportTank(bool there, float moved)
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[HOSTCHECK] TANK map=%s payload=%d ahead=%d health=%d mission=%d start=%.0f moved=%.0f skipped=%d there=%d panel=%d",
        map, g_TankAhead >= 0, g_TankAhead, g_TankScaled, g_TankMission, g_TankFromCart, moved, g_TankSkipped, there, g_TankPanel > 0 ? g_TankPanel : 0);
    SetTankServerScale(0);
    SetStandInHuman(false);
    AOT_LoadMission(g_TankOwnMission);
    CreateTimer(float(TANK_LOAD), Timer_TankLeave, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_TankLeave(Handle timer)
{
    g_TankState = 2;
    LeaveMap();
    return Plugin_Stop;
}
