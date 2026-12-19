// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// In-game test of the Tanks on a payload map (#80, #81, #14, #49), bots only,
// on a test server (sv_lan 1). Run by tools/tank-lane-win.sh, which sets
// aot_popfile to a mission whose wave sends three Tanks one after the other
// (adv_wormhole_wreck wave 4: each comes 10 s after the one before is dead):
//   1. a stand-in bot joins the humans' side and takes no damage; the wave
//      -aot_tank_test_wave (default 4) is started (tf_mvm_jump_to_wave);
//   2. Tank A drives until it has taken a checkpoint (or for
//      -aot_tank_test_a seconds): the capture must be a player's (TF2's capture
//      sound, announcer and HUD flash), the payload bar must follow the Tank
//      (the hidden cart beside it, the watcher's progress up), and on a race
//      (plr_) the other team's cart stays shown. Then the stand-in kills it;
//   3. Tank B must start where A got to, not at the start of the track, with
//      the share of its health left for the track ahead; damage from the world
//      (a map hazard) must not hurt it, the stand-in's must. It drives to the
//      end and starts its bomb deploy; the stand-in kills it 3 s into it: no
//      lost wave may follow;
//   4. Tank C starts where B got to, deploys its bomb and the wave is lost.
//   5. one line, then quit:
//   [TANKTEST] RESULT map=<map> ... pass=<0|1> failed=<checks>

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <tf2>
#include <tf2_stocks>
#include <aot>

#define JOIN_AFTER 10
#define JUMP_AFTER 15
#define GIVE_UP_AFTER 240
#define TANK_COMES 60
#define KILL_INTO_DEPLOY 3
#define DEPLOY_WATCH 30
#define CART_NEAR 400.0

#define STEP_WAIT 0
#define STEP_A 1
#define STEP_B 2
#define STEP_B_KILLED 3
#define STEP_C 4
#define STEP_DONE 5

int g_Step;
int g_Ticks;
int g_StepTicks;
int g_StandIn;
bool g_Mission;
int g_Wave;
bool g_Jumped;
int g_TankRef = INVALID_ENT_REFERENCE;
// Per Tank (A, B, C), from AOT's aot_tank_health trace: start node, share of
// the track ahead (x100), health, mission health.
int g_Seen;
int g_Start[3];
int g_Share[3];
int g_Health[3];
int g_MissionHealth[3];
int g_Nodes;
int g_Points;
int g_CreditedPoints;
int g_CapEvents;
int g_CapPlayers;
int g_Land[3];
int g_Lands;
int g_Follows;
float g_Progress = -1.0;
float g_CartGap = -1.0;
int g_OtherHidden;
int g_Hazard = -1;
int g_PlayerHit = -1;
int g_Deploying;
int g_DeployingB;
int g_DeployingTick = -1;
int g_DeploysAtC = -1;
int g_Hud = -1;
int g_Deploys;
char g_DeployHow[32];
int g_LostAfterKill;
int g_Lost;

public Plugin myinfo =
{
    name = "AOT Tank test",
    author = "AOT contributors",
    description = "Bots-only in-game test of AOT's Tanks on a payload map",
    version = "1",
    url = ""
};

#include "aot_tank_test/players.inc"

public void OnPluginStart()
{
    HookEvent("mvm_begin_wave", Event_Wave, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", Event_WaveFailed, EventHookMode_PostNoCopy);
    HookEvent("teamplay_point_captured", Event_Captured);
}

public void OnMapStart()
{
    g_Step = STEP_WAIT;
    g_Ticks = 0;
    g_StepTicks = 0;
    g_StandIn = 0;
    g_Mission = false;
    g_Wave = GetCommandLineParamInt("-aot_tank_test_wave", 4);
    CreateTimer(1.0, Timer_Tick, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

public void AOT_OnMissionLoaded(const char[] map, const char[] popfile)
{
    g_Mission = true;
    PrintToServer("[TANKTEST] mission loaded map=%s mission=%s human_team=%d wave=%d", map, popfile, AOT_GetHumanTeam(), g_Wave);
    ServerCommand("tf_mvm_min_players_to_start 1");
}

public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "aot_tank_health"))
    {
        if (g_Seen < 3)
        {
            g_Start[g_Seen] = Field(detail, "node");
            g_Share[g_Seen] = RoundToNearest(FieldFloat(detail, "share", -1.0) * 100.0);
            g_Health[g_Seen] = Field(detail, "health");
            g_MissionHealth[g_Seen] = Field(detail, "mission");
        }
        g_Nodes = Field(detail, "nodes");
        g_Seen++;
        PrintToServer("[TANKTEST] tank %d came t=%d step=%d %s", g_Seen, g_Ticks, g_Step, detail);
    }
    else if (StrEqual(kind, "aot_tank_point"))
    {
        g_Points++;
        g_CreditedPoints += Field(detail, "capper") > 0 ? 1 : 0;
        PrintToServer("[TANKTEST] tank point t=%d %s", g_Ticks, detail);
    }
    else if (StrEqual(kind, "aot_tank_cart_land"))
    {
        if (g_Lands < 3)
        {
            g_Land[g_Lands] = Field(detail, "node");
        }
        g_Lands++;
        PrintToServer("[TANKTEST] cart landed t=%d %s", g_Ticks, detail);
    }
    else if (StrEqual(kind, "aot_tank_cart_follow"))
    {
        g_Follows++;
    }
    else if (StrEqual(kind, "aot_tank_deploying"))
    {
        g_Deploying++;
        if (g_Step == STEP_B)
        {
            g_DeployingB++;
            g_DeployingTick = g_StepTicks;
        }
        PrintToServer("[TANKTEST] deploying t=%d step=%d %s", g_Ticks, g_Step, detail);
    }
    else if (StrEqual(kind, "aot_tank_deploy"))
    {
        g_Deploys++;
        int at = StrContains(detail, "how=");
        if (at != -1)
        {
            strcopy(g_DeployHow, sizeof(g_DeployHow), detail[at + 4]);
        }
        else
        {
            strcopy(g_DeployHow, sizeof(g_DeployHow), "?");
        }
        ReplaceString(g_DeployHow, sizeof(g_DeployHow), " ", "_");
        PrintToServer("[TANKTEST] deploy t=%d step=%d %s", g_Ticks, g_Step, detail);
    }
}

public void Event_Wave(Event event, const char[] name, bool dontBroadcast)
{
    int wave = Wave();
    PrintToServer("[TANKTEST] wave began wave=%d step=%d t=%d", wave, g_Step, g_Ticks);
    if (g_Step == STEP_WAIT && wave == g_Wave)
    {
        NextStep(STEP_A);
    }
    else if (g_Step == STEP_WAIT)
    {
        // The ready came first: the wave starts over at the one wanted.
        g_Jumped = false;
        g_StepTicks = JUMP_AFTER - 3;
    }
}

public void Event_WaveFailed(Event event, const char[] name, bool dontBroadcast)
{
    // TF2 sends it on a wave jump too.
    if (g_Step == STEP_WAIT)
    {
        return;
    }
    g_Lost++;
    if (g_Step == STEP_B_KILLED)
    {
        g_LostAfterKill++;
    }
    PrintToServer("[TANKTEST] WAVE-FAILED step=%d t=%d deploys=%d", g_Step, g_Ticks, g_Deploys);
}

public void Event_Captured(Event event, const char[] name, bool dontBroadcast)
{
    if (g_Step == STEP_WAIT || event.GetInt("team") != RobotSide())
    {
        return;
    }
    char cappers[MAXPLAYERS + 1];
    event.GetString("cappers", cappers, sizeof(cappers));
    g_CapEvents++;
    g_CapPlayers += cappers[0] != '\0' ? 1 : 0;
    PrintToServer("[TANKTEST] point %d captured by the robots' side, %d capper(s), t=%d", event.GetInt("cp"), strlen(cappers), g_Ticks);
}

void NextStep(int step)
{
    g_Step = step;
    g_StepTicks = 0;
}

// With Tank A out: the payload bar and the carts.
void MeasureCart(int tank)
{
    int watcher = RobotWatcher();
    int cart = watcher != -1 ? WatcherCart(watcher) : -1;
    if (cart == -1)
    {
        return;
    }
    g_Progress = GetEntPropFloat(watcher, Prop_Send, "m_flTotalProgress");
    g_Hud = GameRules_GetProp("m_nHudType");
    float at[3];
    float origin[3];
    GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", at);
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", origin);
    at[2] = origin[2];
    g_CartGap = GetVectorDistance(at, origin);
    g_OtherHidden = 0;
    int other = -1;
    while ((other = FindEntityByClassname(other, "team_train_watcher")) != -1)
    {
        int otherCart = other != watcher && !GetEntProp(other, Prop_Data, "m_bDisabled") ? WatcherCart(other) : -1;
        if (otherCart != -1 && otherCart != cart && GetEntityRenderMode(otherCart) == RENDER_NONE)
        {
            g_OtherHidden++;
        }
    }
}

public Action Timer_Tick(Handle timer)
{
    if (g_Step == STEP_DONE)
    {
        return Plugin_Stop;
    }
    g_Ticks++;
    g_StepTicks++;
    if (!g_Mission)
    {
        return g_Ticks >= GIVE_UP_AFTER ? Finish("no mission loaded") : Plugin_Continue;
    }
    int standIn = g_Ticks >= JOIN_AFTER ? StandIn() : 0;
    int limitA = GetCommandLineParamInt("-aot_tank_test_a", 240);
    int limitB = GetCommandLineParamInt("-aot_tank_test_b", 480);
    int tank = g_Step != STEP_WAIT ? CurrentTank() : -1;
    if (g_Step != STEP_WAIT && g_Step != STEP_A)
    {
        KillRobots(standIn);
    }
    if (g_StepTicks % 15 == 0)
    {
        PrintToServer("[TANKTEST] STATE t=%d step=%d tank=%d seen=%d points=%d follows=%d lands=%d deploying=%d deploys=%d lost=%d", g_Ticks, g_Step, tank, g_Seen, g_Points, g_Follows, g_Lands, g_Deploying, g_Deploys, g_Lost);
    }
    switch (g_Step)
    {
        case STEP_WAIT:
        {
            if (g_StepTicks >= JUMP_AFTER && !g_Jumped && standIn > 0)
            {
                g_Jumped = true;
                PrintToServer("[TANKTEST] jumping to wave %d", g_Wave);
                int flags = GetCommandFlags("tf_mvm_jump_to_wave");
                SetCommandFlags("tf_mvm_jump_to_wave", flags & ~FCVAR_CHEAT);
                ServerCommand("tf_mvm_jump_to_wave %d", g_Wave);
                ServerExecute();
                SetCommandFlags("tf_mvm_jump_to_wave", flags);
            }
            else if (g_Jumped && g_StepTicks > JUMP_AFTER + 3)
            {
                Ready(standIn);
            }
            if (g_Ticks >= GIVE_UP_AFTER)
            {
                return Finish("no wave began");
            }
        }
        case STEP_A:
        {
            if (tank == -1)
            {
                return g_StepTicks >= TANK_COMES ? Finish("no Tank came") : Plugin_Continue;
            }
            MeasureCart(tank);
            if (g_Points > 0 || g_StepTicks >= limitA)
            {
                PrintToServer("[TANKTEST] tank A: points=%d progress=%.2f cart_gap=%.0f other_hidden=%d follows=%d; the stand-in kills it t=%d",
                    g_Points, g_Progress, g_CartGap, g_OtherHidden, g_Follows, g_Ticks);
                KillTank(standIn, tank);
                NextStep(STEP_B);
            }
        }
        case STEP_B:
        {
            if (tank == -1)
            {
                return g_StepTicks >= TANK_COMES ? Finish("Tank B did not come") : Plugin_Continue;
            }
            if (g_Hazard == -1 && g_Seen >= 2)
            {
                // The world's damage (a map's hazard) and then the stand-in's,
                // both through the Tank's damage hooks (AOT's among them).
                int before = GetEntProp(tank, Prop_Data, "m_iHealth");
                SDKHooks_TakeDamage(tank, 0, 0, 5000.0, DMG_BLAST, -1, NULL_VECTOR, NULL_VECTOR, false);
                int after = GetEntProp(tank, Prop_Data, "m_iHealth");
                SDKHooks_TakeDamage(tank, standIn, standIn, 100.0, DMG_BULLET, -1, NULL_VECTOR, NULL_VECTOR, false);
                int hit = GetEntProp(tank, Prop_Data, "m_iHealth");
                g_Hazard = after == before ? 1 : 0;
                g_PlayerHit = hit < after ? 1 : 0;
                PrintToServer("[TANKTEST] tank B health %d, after the world's 5000 %d, after the stand-in's 100 %d", before, after, hit);
            }
            if (g_DeployingB > 0 && g_StepTicks - g_DeployingTick >= KILL_INTO_DEPLOY)
            {
                PrintToServer("[TANKTEST] tank B deploys; the stand-in kills it %d s into it t=%d", KILL_INTO_DEPLOY, g_Ticks);
                KillTank(standIn, tank);
                NextStep(STEP_B_KILLED);
            }
            else if (g_StepTicks >= limitB)
            {
                return Finish("Tank B did not reach the end");
            }
        }
        case STEP_B_KILLED:
        {
            // Until Tank C comes, nothing may win the wave for B.
            if (g_Seen >= 3 || g_StepTicks >= TANK_COMES)
            {
                g_DeploysAtC = g_Deploys;
                NextStep(STEP_C);
            }
        }
        case STEP_C:
        {
            if (g_Deploys > 0 && (g_Lost > 0 || g_StepTicks >= DEPLOY_WATCH))
            {
                return Finish("");
            }
            if (g_StepTicks >= 240)
            {
                return Finish("Tank C did not deploy");
            }
        }
    }
    return Plugin_Continue;
}

Action Finish(const char[] stopped)
{
    g_Step = STEP_DONE;
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    char failed[256];
    // A: took a checkpoint, as a player's capture, the bar with the Tank.
    if (g_Points == 0) StrCat(failed, sizeof(failed), "a_points,");
    if (g_CreditedPoints == 0 || g_CapPlayers == 0) StrCat(failed, sizeof(failed), "a_capture_sound,");
    if (g_Progress < 0.05 || g_CartGap < 0.0 || g_CartGap > CART_NEAR) StrCat(failed, sizeof(failed), "a_hud,");
    if (g_OtherHidden > 0) StrCat(failed, sizeof(failed), "other_cart,");
    // B: from where A got to, with less health; only players hurt it.
    if (g_Seen < 2 || g_Lands < 1 || g_Start[1] <= 1 || g_Start[1] < g_Land[0] - 1) StrCat(failed, sizeof(failed), "b_start,");
    if (g_Seen < 2 || g_Share[1] >= 100 || g_Health[1] >= g_MissionHealth[1]) StrCat(failed, sizeof(failed), "b_health,");
    if (g_Hazard != 1 || g_PlayerHit != 1) StrCat(failed, sizeof(failed), "b_damage,");
    if (g_DeployingB == 0) StrCat(failed, sizeof(failed), "b_end,");
    if (g_LostAfterKill > 0 || g_DeploysAtC != 0) StrCat(failed, sizeof(failed), "b_kill_in_deploy_won,");
    // C: from where B got to, deploys and wins.
    if (g_Seen < 3 || g_Lands < 2 || g_Start[2] < g_Land[1] - 1) StrCat(failed, sizeof(failed), "c_start,");
    if (g_Deploys == 0 || g_Lost == 0) StrCat(failed, sizeof(failed), "c_deploy,");
    if (stopped[0] != '\0')
    {
        StrCat(failed, sizeof(failed), "stopped,");
    }
    int pass = failed[0] == '\0' ? 1 : 0;
    PrintToServer("[TANKTEST] RESULT map=%s human_team=%d nodes=%d tanks=%d a_start=%d a_points=%d credited=%d cap_events=%d cap_players=%d a_progress=%.2f hud=%d a_cart_gap=%.0f other_hidden=%d follows=%d lands=%d,%d b_start=%d b_share=%d b_health=%d/%d hazard=%d player_hit=%d deploying=%d/%d deploys_at_c=%d lost_after_kill=%d c_start=%d c_health=%d/%d deploys=%d how=%s lost=%d stopped=\"%s\" pass=%d failed=%s",
        map, AOT_GetHumanTeam(), g_Nodes, g_Seen, g_Start[0], g_Points, g_CreditedPoints, g_CapEvents, g_CapPlayers, g_Progress, g_Hud, g_CartGap, g_OtherHidden, g_Follows,
        g_Land[0], g_Land[1], g_Start[1], g_Share[1], g_Health[1], g_MissionHealth[1], g_Hazard, g_PlayerHit, g_DeployingB, g_Deploying, g_DeploysAtC, g_LostAfterKill,
        g_Start[2], g_Health[2], g_MissionHealth[2], g_Deploys, g_DeployHow[0] != '\0' ? g_DeployHow : "none", g_Lost, stopped, pass, failed[0] != '\0' ? failed : "none");
    CreateTimer(3.0, Timer_Quit, _, TIMER_FLAG_NO_MAPCHANGE);
    return Plugin_Stop;
}

public Action Timer_Quit(Handle timer)
{
    ServerCommand("quit");
    return Plugin_Stop;
}
