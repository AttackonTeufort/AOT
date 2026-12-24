// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_WALK_LOOK_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_WALK_LOOK_INCLUDED

// The AOT host check: what a wave has for the humans attacking as BLU, the
// WALKWAVE line of walk.inc: the timer on the HUD, the points in play, the
// respawn times, the spawn points and the cart. Included from walk.inc.

// The round timer TF2 shows to BLU: the one it draws, switched on.
int FindShownTimer()
{
    int timer = -1;
    while ((timer = FindEntityByClassname(timer, "team_round_timer")) != -1)
    {
        if (GetEntProp(timer, Prop_Send, "m_bShowInHUD") && !GetEntProp(timer, Prop_Send, "m_bIsDisabled"))
        {
            return timer;
        }
    }
    return -1;
}

float TimerLeft(int timer)
{
    return GetEntProp(timer, Prop_Send, "m_bTimerPaused") ? GetEntPropFloat(timer, Prop_Send, "m_flTimeRemaining") : GetEntPropFloat(timer, Prop_Send, "m_flTimerEndTime") - GetGameTime();
}

// Seconds on the clock that loses the wave for BLU.
float AttackClockLeft()
{
    int timer = GameRules_GetProp("m_bPlayingKoth") ? GameRules_GetPropEnt("m_hRedKothTimer") : FindShownTimer();
    return timer > MaxClients && IsValidEntity(timer) ? TimerLeft(timer) : 0.0;
}

// The clock that loses the wave for BLU is at seconds now: the map's timer, or
// RED's on a hill that RED holds.
void ExpireAttackClock(int seconds)
{
    int timer = FindShownTimer();
    if (GameRules_GetProp("m_bPlayingKoth"))
    {
        timer = GameRules_GetPropEnt("m_hRedKothTimer");
        int point = FindEntityByClassname(-1, "team_control_point");
        SetVariantInt(view_as<int>(TFTeam_Red));
        AcceptEntityInput(point, "SetOwner");
        // A disabled clock ignores SetTime, and AOT starts this one only on
        // its next tick.
        if (timer > MaxClients && IsValidEntity(timer))
        {
            AcceptEntityInput(timer, "Enable");
        }
    }
    if (timer > MaxClients && IsValidEntity(timer))
    {
        SetVariantInt(seconds);
        AcceptEntityInput(timer, "SetTime");
    }
}

void PrintWalkWave(int standIn)
{
    char map[PLATFORM_MAX_PATH];
    char points[64];
    char timerName[64];
    GetCurrentMap(map, sizeof(map));
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    bool rounds = GetEntProp(resource, Prop_Send, "m_bPlayingMiniRounds") != 0;
    int count = GetEntProp(resource, Prop_Send, "m_iNumControlPoints");
    for (int index = 0; index < count; index++)
    {
        if (!rounds || GetEntProp(resource, Prop_Send, "m_bInMiniRound", _, index))
        {
            Format(points, sizeof(points), "%s%s%d", points, points[0] != '\0' ? "," : "", index);
        }
    }
    strcopy(timerName, sizeof(timerName), "none");
    int total = 0;
    float left = 0.0;
    int timer = FindShownTimer();
    if (GameRules_GetProp("m_bPlayingKoth"))
    {
        strcopy(timerName, sizeof(timerName), "koth");
        timer = GameRules_GetPropEnt("m_hRedKothTimer");
    }
    else if (timer != -1)
    {
        GetEntPropString(timer, Prop_Data, "m_iName", timerName, sizeof(timerName));
    }
    if (timer > MaxClients)
    {
        // As AOT reads it (attack_timer.inc): never over the most the map allows.
        total = GetEntProp(timer, Prop_Send, "m_nTimerInitialLength");
        int most = GetEntProp(timer, Prop_Send, "m_nTimerMaxLength");
        total = most > 0 && most < total ? most : total;
        left = TimerLeft(timer);
    }
    WatchDoors();
    int doors = 0;
    for (int i = 0; i < PLAY_MAX_DOORS; i++)
    {
        doors += EntRefToEntIndex(g_Doors[i]) != INVALID_ENT_REFERENCE && (g_DoorState[i] == 0 || g_DoorState[i] == 2) ? 1 : 0;
    }
    PrintToServer("[HOSTCHECK] WALKWAVE map=%s wave=%d try=%d points=%s base=%d timer=%s total=%d left=%.0f respawn=%.0f/%.0f robots=%d far=%d blu=%.0f cart=%.0f doors=%d",
        map, g_WalkWave, g_WalkTry, points[0] != '\0' ? points : "none", GetEntProp(resource, Prop_Send, "m_iBaseControlPoints", _, view_as<int>(TFTeam_Red)),
        timerName[0] != '\0' ? timerName : "unnamed", total, left,
        GameRules_GetPropFloat("m_TeamRespawnWaveTimes", view_as<int>(TFTeam_Blue)), GameRules_GetPropFloat("m_TeamRespawnWaveTimes", view_as<int>(TFTeam_Red)),
        g_WalkRobots, g_WalkFar, SpawnDistance(standIn, HumanSide()), CartDistance(), doors);
}

// The payload watcher that is on; -1 on a map without a cart.
int FindWalkWatcher()
{
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (!GetEntProp(watcher, Prop_Data, "m_bDisabled"))
        {
            return watcher;
        }
    }
    return -1;
}

int FindWalkCart()
{
    char name[64];
    char wanted[64];
    int watcher = FindWalkWatcher();
    int train = -1;
    if (watcher == -1)
    {
        return -1;
    }
    GetEntPropString(watcher, Prop_Data, "m_iszTrain", wanted, sizeof(wanted));
    while ((train = FindEntityByClassname(train, "func_tracktrain*")) != -1)
    {
        GetEntPropString(train, Prop_Data, "m_iName", name, sizeof(name));
        if (StrEqual(name, wanted, false))
        {
            return train;
        }
    }
    return -1;
}

// From the cart to the first node of the track that is on.
float CartDistance()
{
    int cart = FindWalkCart();
    if (cart == -1)
    {
        return -1.0;
    }
    char start[64];
    char name[64];
    float from[3];
    float at[3];
    GetEntPropString(FindWalkWatcher(), Prop_Data, "m_iszStartNode", start, sizeof(start));
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", from);
    int node = -1;
    while ((node = FindEntityByClassname(node, "path_track")) != -1)
    {
        GetEntPropString(node, Prop_Data, "m_iName", name, sizeof(name));
        if (StrEqual(name, start, false))
        {
            GetEntPropVector(node, Prop_Data, "m_vecAbsOrigin", at);
            return GetVectorDistance(from, at);
        }
    }
    return -2.0;
}

// From a player to the nearest of the map's own spawn points its team can use.
float SpawnDistance(int client, int team)
{
    float from[3];
    float at[3];
    float best = 99999.0;
    GetClientAbsOrigin(client, from);
    int spawn = -1;
    while ((spawn = FindEntityByClassname(spawn, "info_player_teamspawn")) != -1)
    {
        if (GetEntProp(spawn, Prop_Data, "m_iTeamNum") != team || GetEntProp(spawn, Prop_Data, "m_bDisabled") || GetEntProp(spawn, Prop_Data, "m_iHammerID") == 0)
        {
            continue;
        }
        GetEntPropVector(spawn, Prop_Data, "m_vecAbsOrigin", at);
        float distance = GetVectorDistance(from, at);
        best = distance < best ? distance : best;
    }
    return best;
}
