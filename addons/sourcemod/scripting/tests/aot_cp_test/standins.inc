// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// aot_cp_test.sp: the stand-ins (bots AOT treats as humans, aot_test_human;
// they take no damage), moving them onto a point, and the robots they kill.
// Included from aot_cp_test.sp after its globals.

int Stand(int index)
{
    int client = GetClientOfUserId(g_StandIn[index]);
    return client > 0 && IsClientInGame(client) ? client : 0;
}

int StandInIndex(int client)
{
    for (int index = 0; index < STAND_INS; index++)
    {
        if (client > 0 && Stand(index) == client)
        {
            return index;
        }
    }
    return -1;
}

// The rules and gate tests play three (a Scout first), the spread test one.
int StandInCount()
{
    return g_Mode != MODE_SPREAD ? STAND_INS : 1;
}

void JoinStandIns()
{
    for (int index = 0; index < StandInCount(); index++)
    {
        int client = Stand(index);
        if (client == 0)
        {
            // TF2 would kick an idle stand-in.
            ServerCommand("mp_idledealmethod 0");
            client = CreateFakeClient(g_Names[index]);
            if (client <= 0)
            {
                continue;
            }
            g_StandIn[index] = GetClientUserId(client);
            ServerCommand("aot_test_human #%d 1", g_StandIn[index]);
            ServerExecute();
            SDKHook(client, SDKHook_OnTakeDamage, OnStandInDamage);
        }
        if (g_HumanTeam > 1 && GetClientTeam(client) != g_HumanTeam)
        {
            ChangeClientTeam(client, g_HumanTeam);
            TF2_SetPlayerClass(client, index == 0 && g_Mode != MODE_SPREAD ? TFClass_Scout : TFClass_Soldier, false, true);
            TF2_RespawnPlayer(client);
        }
    }
}

public Action OnStandInDamage(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    damage = 0.0;
    return Plugin_Handled;
}

void ReadyStandIns()
{
    for (int index = 0; index < StandInCount(); index++)
    {
        int client = Stand(index);
        if (client > 0)
        {
            FakeClientCommand(client, "tournament_player_readystate 1");
        }
    }
}

// Onto the point, one a second in the order of their index (the order they
// count in); one that left it (pushed, or respawned) goes back.
void PlaceStandIns(int index, int from)
{
    if (g_PhaseTicks < from || !g_HasSpot)
    {
        return;
    }
    for (int row = 0; row < STAND_INS; row++)
    {
        int client = Stand(row);
        if (client == 0 || !IsPlayerAlive(client) || g_PhaseTicks < from + row || IsOnPoint(client, index, 16.0))
        {
            continue;
        }
        float still[3];
        TeleportEntity(client, g_Spot, NULL_VECTOR, still);
        g_Placed++;
        if (g_Placed <= 12)
        {
            PrintToServer("[CPTEST] %s (client %d) moved onto point %d at %.0f %.0f %.0f", g_Names[row], client, index, g_Spot[0], g_Spot[1], g_Spot[2]);
        }
    }
}

// Every robot (onPoint -1), or the ones on that point.
void KillRobots(int onPoint)
{
    int killer = Stand(0);
    for (int client = 1; client <= MaxClients; client++)
    {
        if (killer == 0 || !IsRobot(client) || !IsPlayerAlive(client) || (onPoint != -1 && !IsOnPoint(client, onPoint, 96.0)))
        {
            continue;
        }
        SDKHooks_TakeDamage(client, killer, killer, float(GetClientHealth(client) + 100000), DMG_BULLET);
        if (IsPlayerAlive(client))
        {
            ForcePlayerSuicide(client);
        }
    }
}

// The humans' clock stops: the test waits on the robots, not on the clock.
void PauseRoundTimers()
{
    int timer = -1;
    while ((timer = FindEntityByClassname(timer, "team_round_timer")) != -1)
    {
        AcceptEntityInput(timer, "Pause");
    }
}

public void Event_Death(Event event, const char[] name, bool dontBroadcast)
{
    int victim = GetClientOfUserId(event.GetInt("userid"));
    if (IsRobot(victim))
    {
        g_RobotDeaths++;
        return;
    }
    int index = StandInIndex(victim);
    if (index != -1)
    {
        PrintToServer("[CPTEST] %s died: attacker %d, damage bits %d, step %d", g_Names[index], event.GetInt("attacker"), event.GetInt("damagebits"), g_Step);
    }
}

int RobotSide()
{
    return g_HumanTeam == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
}

bool IsRobot(int client)
{
    return client >= 1 && client <= MaxClients && IsClientInGame(client) && AOT_IsMissionBot(client) && GetClientTeam(client) == RobotSide();
}

bool IsWaveRunning()
{
    int resource = Resource();
    return resource != -1 && GetEntProp(resource, Prop_Send, "m_bMannVsMachineBetweenWaves") == 0;
}
