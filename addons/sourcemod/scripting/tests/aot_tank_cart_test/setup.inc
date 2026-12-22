// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The Tank cart test's stand-in, wave, robots, Tank and cart.
// Included from tests/aot_tank_cart_test.sp.

// The robot at the cart (user ID), spared by KeepRobots.
int g_Pusher;

// The number after key= in a trace's detail, or -1.
int Field(const char[] detail, const char[] key)
{
    char wanted[32];
    int length = FormatEx(wanted, sizeof(wanted), "%s=", key);
    for (int at = 0; detail[at] != '\0'; at++)
    {
        if ((at == 0 || detail[at - 1] == ' ') && strncmp(detail[at], wanted, length) == 0)
        {
            return StringToInt(detail[at + length]);
        }
    }
    return -1;
}

int HumanSide()
{
    return AOT_GetHumanTeam() == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
}

int RobotSide()
{
    return HumanSide() == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
}

void JumpToWave()
{
    PrintToServer("[TANKCART] jumping to wave %d t=%d", WAVE, g_Ticks);
    int flags = GetCommandFlags("tf_mvm_jump_to_wave");
    SetCommandFlags("tf_mvm_jump_to_wave", flags & ~FCVAR_CHEAT);
    ServerCommand("tf_mvm_jump_to_wave %d", WAVE);
    ServerExecute();
    SetCommandFlags("tf_mvm_jump_to_wave", flags);
}

int StandIn()
{
    int client = GetClientOfUserId(g_StandIn);
    if (client > 0 && IsClientInGame(client))
    {
        if (GetClientTeam(client) != HumanSide())
        {
            JoinSide(client);
        }
        return client;
    }
    ServerCommand("mp_idledealmethod 0");
    client = CreateFakeClient("Tank Cart Test");
    if (client <= 0)
    {
        return 0;
    }
    g_StandIn = GetClientUserId(client);
    JoinSide(client);
    SDKHook(client, SDKHook_OnTakeDamage, OnStandInDamage);
    return client;
}

void JoinSide(int client)
{
    ChangeClientTeam(client, HumanSide());
    TF2_SetPlayerClass(client, TFClass_Soldier, false, true);
    TF2_RespawnPlayer(client);
}

public Action OnStandInDamage(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    damage = 0.0;
    return Plugin_Handled;
}

void Ready(int standIn)
{
    if (standIn <= 0 || g_WaitTicks % 5 != 0)
    {
        return;
    }
    if (!IsPlayerAlive(standIn))
    {
        TF2_RespawnPlayer(standIn);
    }
    FakeClientCommand(standIn, "tournament_player_readystate 1");
}

bool IsRobot(int client)
{
    return IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client) && GetClientTeam(client) == RobotSide();
}

// Only the robot that is to push may come near the cart. While the last Tank's
// cart is watched the robots stay alive where they spawned: the wave goes on.
void KeepRobots(int standIn)
{
    bool watched = g_Case == CASE_OWN && g_Phase == PHASE_SHOWN;
    int cart = watched ? RobotCart() : -1;
    int pusher = GetClientOfUserId(g_Pusher);
    if (g_Case == CASE_PUSH && (pusher <= 0 || !IsRobot(pusher)))
    {
        g_Pusher = 0;
        pusher = 0;
    }
    float at[3];
    float place[3];
    if (cart != -1)
    {
        GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", at);
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (client == standIn || !IsRobot(client))
        {
            continue;
        }
        if (g_Case == CASE_PUSH && (pusher == 0 || pusher == client))
        {
            pusher = client;
            g_Pusher = GetClientUserId(client);
            continue;
        }
        GetEntPropVector(client, Prop_Data, "m_vecAbsOrigin", place);
        if (cart != -1 && GetVectorDistance(at, place) > 800.0)
        {
            SetEntityMoveType(client, MOVETYPE_NONE);
            continue;
        }
        ForcePlayerSuicide(client);
    }
}

void KillTank(int standIn, int tank)
{
    SDKHooks_TakeDamage(tank, standIn, standIn, float(GetEntProp(tank, Prop_Data, "m_iHealth") + 100000), DMG_BULLET);
}

int CurrentTank()
{
    int tank = EntRefToEntIndex(g_TankRef);
    if (tank != INVALID_ENT_REFERENCE && GetEntProp(tank, Prop_Data, "m_iHealth") > 0)
    {
        return tank;
    }
    tank = -1;
    while ((tank = FindEntityByClassname(tank, "tank_boss")) != -1)
    {
        if (GetEntProp(tank, Prop_Data, "m_iHealth") > 0)
        {
            g_TankRef = EntIndexToEntRef(tank);
            return tank;
        }
    }
    return -1;
}

// The robots' enabled train watcher, or -1.
int RobotWatcher()
{
    int watcher = -1;
    int found = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (!GetEntProp(watcher, Prop_Data, "m_bDisabled") && (found == -1 || GetEntProp(watcher, Prop_Send, "m_iTeamNum") == RobotSide()))
        {
            found = watcher;
        }
    }
    return found;
}

int RobotCart()
{
    int watcher = RobotWatcher();
    if (watcher == -1)
    {
        return -1;
    }
    char train[128];
    GetEntPropString(watcher, Prop_Data, "m_iszTrain", train, sizeof(train));
    return FindNamed("func_tracktrain", train);
}

int FindNamed(const char[] classname, const char[] wanted)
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

float Progress()
{
    int watcher = RobotWatcher();
    return watcher != -1 ? GetEntPropFloat(watcher, Prop_Send, "m_flTotalProgress") : -1.0;
}
