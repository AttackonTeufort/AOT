// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The Tank hit test's stand-in, wave, robots and Tank.
// Included from tests/aot_tank_hit_test.sp.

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

void JumpToWave()
{
    PrintToServer("[TANKHIT] jumping to wave %d", g_Wave);
    int flags = GetCommandFlags("tf_mvm_jump_to_wave");
    SetCommandFlags("tf_mvm_jump_to_wave", flags & ~FCVAR_CHEAT);
    ServerCommand("tf_mvm_jump_to_wave %d", g_Wave);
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
    client = CreateFakeClient("Tank Hit Test");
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

// Every robot but the Tanks: they would stand in the way of the shots.
void KillRobots(int standIn)
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (client != standIn && IsClientInGame(client) && AOT_IsMissionBot(client) && GetClientTeam(client) == RobotSide() && IsPlayerAlive(client))
        {
            ForcePlayerSuicide(client);
        }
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
    // A Tank gone mid-test is told apart from the next one.
    if (g_Phase != PHASE_NONE)
    {
        return -1;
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
