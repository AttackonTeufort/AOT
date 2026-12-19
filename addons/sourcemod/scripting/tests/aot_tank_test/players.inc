// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The Tank test's stand-in, robots, Tanks and carts, and its trace reading.
// Included from tests/aot_tank_test.sp.

// The value of key=<n> in a trace's detail, or fallback.
int Field(const char[] detail, const char[] key, int fallback = -1)
{
    float value = FieldFloat(detail, key, float(fallback));
    return RoundToFloor(value + 0.0001);
}

float FieldFloat(const char[] detail, const char[] key, float fallback)
{
    char wanted[32];
    FormatEx(wanted, sizeof(wanted), "%s=", key);
    int length = strlen(wanted);
    for (int at = 0; detail[at] != '\0'; at++)
    {
        if ((at == 0 || detail[at - 1] == ' ') && strncmp(detail[at], wanted, length) == 0)
        {
            return StringToFloat(detail[at + length]);
        }
    }
    return fallback;
}

int HumanSide()
{
    return AOT_GetHumanTeam() == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
}

int RobotSide()
{
    return HumanSide() == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
}

int Wave()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    return resource != -1 ? GetEntProp(resource, Prop_Send, "m_nMannVsMachineWaveCount") : 0;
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
    client = CreateFakeClient("Tank Test");
    if (client <= 0)
    {
        return 0;
    }
    g_StandIn = GetClientUserId(client);
    if (HumanSide() == view_as<int>(TFTeam_Blue))
    {
        ServerCommand("aot_test_human #%d 1", g_StandIn);
        ServerExecute();
    }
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
    if (standIn <= 0 || g_StepTicks % 5 != 0)
    {
        return;
    }
    if (!IsPlayerAlive(standIn))
    {
        TF2_RespawnPlayer(standIn);
    }
    FakeClientCommand(standIn, "tournament_player_readystate 1");
}

// Every robot but the Tanks: they could push the cart while no Tank is out.
void KillRobots(int standIn)
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (client == standIn || !IsClientInGame(client) || !AOT_IsMissionBot(client) || GetClientTeam(client) != RobotSide() || !IsPlayerAlive(client))
        {
            continue;
        }
        SDKHooks_TakeDamage(client, standIn, standIn, float(GetClientHealth(client) + 100000), DMG_BULLET);
        if (IsPlayerAlive(client))
        {
            ForcePlayerSuicide(client);
        }
    }
}

void KillTank(int standIn, int tank)
{
    SDKHooks_TakeDamage(tank, standIn, standIn, float(GetEntProp(tank, Prop_Data, "m_iHealth") + 100000), DMG_BULLET);
}

// The Tank in play now, a new one first.
int CurrentTank()
{
    int tank = EntRefToEntIndex(g_TankRef);
    if (tank != INVALID_ENT_REFERENCE && GetEntProp(tank, Prop_Data, "m_iHealth") > 0)
    {
        return tank;
    }
    g_TankRef = INVALID_ENT_REFERENCE;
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

// The robots' enabled train watcher, and its cart.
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

int WatcherCart(int watcher)
{
    char train[128];
    GetEntPropString(watcher, Prop_Data, "m_iszTrain", train, sizeof(train));
    char name[128];
    int cart = -1;
    while (train[0] != '\0' && (cart = FindEntityByClassname(cart, "func_tracktrain")) != -1)
    {
        GetEntPropString(cart, Prop_Data, "m_iName", name, sizeof(name));
        if (StrEqual(name, train))
        {
            return cart;
        }
    }
    return -1;
}
