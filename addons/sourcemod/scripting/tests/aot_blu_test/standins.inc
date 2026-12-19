// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// aot_blu_test.sp: the three stand-ins on BLU (Keep, Room, Dead), where they
// are moved and what is looked at around wave 2's start, and the spawn rooms.
// Included from aot_blu_test.sp after its globals.

// ---- Stand-ins --------------------------------------------------------------------

int Stand(int index)
{
    int client = GetClientOfUserId(g_StandIn[index]);
    return client > 0 && IsClientInGame(client) ? client : 0;
}

void JoinStandIn(int index)
{
    int client = Stand(index);
    if (client == 0)
    {
        // TF2 would kick an idle stand-in.
        ServerCommand("mp_idledealmethod 0");
        client = CreateFakeClient(g_Names[index]);
        if (client <= 0)
        {
            return;
        }
        g_StandIn[index] = GetClientUserId(client);
        ServerCommand("aot_test_human #%d 1", g_StandIn[index]);
        ServerExecute();
        SDKHook(client, SDKHook_OnTakeDamage, OnStandInDamage);
    }
    if (GetClientTeam(client) != view_as<int>(TFTeam_Blue))
    {
        ChangeClientTeam(client, view_as<int>(TFTeam_Blue));
        TF2_SetPlayerClass(client, TFClass_Soldier, false, true);
        TF2_RespawnPlayer(client);
    }
}

public Action OnStandInDamage(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    damage = 0.0;
    return Plugin_Handled;
}

int StandInIndex(int client)
{
    for (int index = 0; index < 3; index++)
    {
        if (client > 0 && Stand(index) == client)
        {
            return index;
        }
    }
    return -1;
}

// Every stand-in's death, and who or what killed it: they take no damage.
public void Event_Death(Event event, const char[] name, bool dontBroadcast)
{
    int index = StandInIndex(GetClientOfUserId(event.GetInt("userid")));
    if (index == -1)
    {
        return;
    }
    // From its move ahead in wave 1 until its place after the wave's end is looked at.
    if (index == KEEP && g_KeptEnd == -1 && (g_Step == STEP_PLAY1 ? g_KeepMoved : g_Step == STEP_WAIT2))
    {
        g_KeepDied++;
    }
    char weapon[64];
    event.GetString("weapon", weapon, sizeof(weapon));
    PrintToServer("[BLUTEST] %s died: attacker %d, weapon %s, damage bits %d, step %d, wave running %d",
        g_Names[index], event.GetInt("attacker"), weapon, event.GetInt("damagebits"), g_Step, IsWaveRunning());
}

public void Event_Team(Event event, const char[] name, bool dontBroadcast)
{
    int index = StandInIndex(GetClientOfUserId(event.GetInt("userid")));
    if (index != -1)
    {
        PrintToServer("[BLUTEST] %s goes from team %d to team %d, step %d", g_Names[index], event.GetInt("oldteam"), event.GetInt("team"), g_Step);
    }
}

bool MoveIntoRedRoom(int index)
{
    int client = Stand(index);
    float spot[3];
    if (client == 0 || !IsPlayerAlive(client) || !FindRedRoomSpot(client, spot))
    {
        PrintToServer("[BLUTEST] could not move %s into RED's spawn room", g_Names[index]);
        return false;
    }
    float still[3];
    TeleportEntity(client, spot, NULL_VECTOR, still);
    PrintToServer("[BLUTEST] %s moved into RED's spawn room at %.0f %.0f %.0f", g_Names[index], spot[0], spot[1], spot[2]);
    return true;
}

// A RED spawn point inside a RED spawn room.
bool FindRedRoomSpot(int client, float spot[3])
{
    int point = -1;
    while ((point = FindEntityByClassname(point, "info_player_teamspawn")) != -1)
    {
        if (GetEntProp(point, Prop_Send, "m_iTeamNum") != view_as<int>(TFTeam_Red))
        {
            continue;
        }
        GetEntPropVector(point, Prop_Data, "m_vecAbsOrigin", spot);
        spot[2] += 8.0;
        if (IsPointInRoomOf(client, spot, view_as<int>(TFTeam_Red)))
        {
            return true;
        }
    }
    return false;
}

void MoveKeepAhead()
{
    int keep = Stand(KEEP);
    if (keep == 0 || !IsPlayerAlive(keep))
    {
        return;
    }
    float still[3];
    TeleportEntity(keep, g_Spot, NULL_VECTOR, still);
    g_KeepMoved = true;
    CreateTimer(2.0, Timer_KeepSettled, _, TIMER_FLAG_NO_MAPCHANGE);
}

// Where it stands once it landed.
public Action Timer_KeepSettled(Handle timer)
{
    int keep = Stand(KEEP);
    if (keep > 0)
    {
        GetClientAbsOrigin(keep, g_KeepAt);
        PrintToServer("[BLUTEST] Keep stands ahead of BLU at %.0f %.0f %.0f", g_KeepAt[0], g_KeepAt[1], g_KeepAt[2]);
    }
    return Plugin_Stop;
}

// "Dead" dies once the wave's countdown is nearly over.
void KillDeadBeforeStart()
{
    int dead = Stand(DEAD);
    float restart = GameRules_GetPropFloat("m_flRestartRoundTime");
    // TF2's countdown, or else a while after the ready.
    bool due = restart > 0.0 ? restart - GetGameTime() < 2.5 : g_StepTicks >= READY2_AT + 12;
    if (dead > 0 && IsPlayerAlive(dead) && g_DeadBack == -1 && due)
    {
        g_DeadBack = 0;
        ForcePlayerSuicide(dead);
        PrintToServer("[BLUTEST] Dead dies %.1f s before the wave", restart - GetGameTime());
    }
}

void LookAtWave2Start()
{
    int keep = Stand(KEEP);
    float at[3];
    if (keep > 0 && IsPlayerAlive(keep) && g_KeepMoved)
    {
        GetClientAbsOrigin(keep, at);
        g_Kept = GetVectorDistance(at, g_KeepAt) <= KEEP_GAP ? 1 : 0;
        PrintToServer("[BLUTEST] wave 2: Keep stands %.0f from where it stood", GetVectorDistance(at, g_KeepAt));
    }
    int room = Stand(ROOM);
    g_RoomOut = room > 0 && IsPlayerAlive(room) && !IsInRoomOf(room, view_as<int>(TFTeam_Red)) ? 1 : 0;
    int dead = Stand(DEAD);
    g_DeadBack = dead > 0 && IsPlayerAlive(dead) ? 1 : 0;
    PrintToServer("[BLUTEST] wave 2: Room out of the robots' spawn %d, Dead alive %d (dead at the start %d)", g_RoomOut, g_DeadBack, g_DeadAtStart);
}

void KillRobots()
{
    int killer = Stand(KEEP);
    for (int client = 1; client <= MaxClients; client++)
    {
        if (killer == 0 || !IsRobot(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        SDKHooks_TakeDamage(client, killer, killer, float(GetClientHealth(client) + 100000), DMG_BULLET);
        if (IsPlayerAlive(client))
        {
            ForcePlayerSuicide(client);
        }
    }
    int tank = -1;
    while (killer != 0 && (tank = FindEntityByClassname(tank, "tank_boss")) != -1)
    {
        // The humans' own Tank attacking as BLU: the robots shoot it, the stand-in does not.
        if (GetEntProp(tank, Prop_Send, "m_iTeamNum") == RobotSide())
        {
            SDKHooks_TakeDamage(tank, killer, killer, float(GetEntProp(tank, Prop_Data, "m_iHealth") + 100000), DMG_BULLET);
        }
    }
}

// BLU's clock stops: the robots of the wave take longer than it to come.
void PauseRoundTimers()
{
    int timer = -1;
    while ((timer = FindEntityByClassname(timer, "team_round_timer")) != -1)
    {
        AcceptEntityInput(timer, "Pause");
    }
    PrintToServer("[BLUTEST] BLU's clock paused; the stand-ins clear the wave");
}

// ---- Rooms ----------------------------------------------------------------------

bool IsInRoomOf(int client, int team)
{
    float origin[3];
    GetClientAbsOrigin(client, origin);
    return IsPointInRoomOf(client, origin, team);
}

bool IsPointInRoomOf(int client, const float origin[3], int team)
{
    float mins[3];
    float maxs[3];
    GetClientMins(client, mins);
    GetClientMaxs(client, maxs);
    int room = -1;
    while ((room = FindEntityByClassname(room, "func_respawnroom")) != -1)
    {
        if (GetEntProp(room, Prop_Send, "m_iTeamNum") != team)
        {
            continue;
        }
        TR_ClipRayHullToEntity(origin, origin, mins, maxs, MASK_ALL, room);
        if (TR_StartSolid() || TR_DidHit())
        {
            return true;
        }
    }
    return false;
}

int RobotSide()
{
    return view_as<int>(TFTeam_Red);
}

bool IsWaveRunning()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    return resource != -1 && GetEntProp(resource, Prop_Send, "m_bMannVsMachineBetweenWaves") == 0;
}
