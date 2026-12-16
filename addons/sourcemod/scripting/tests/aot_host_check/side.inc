// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_SIDE_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_SIDE_INCLUDED

// The AOT host check: the humans switch between RED defending and BLU
// attacking while the map runs (AOT's side_live.inc). Only on a server started
// with -aot_host_check_side (host-check.ts does that when AOT_CHECK_SIDE is
// set). It runs first when the map is left, after wave 1 was won:
//  1. the stand-in is made a test human (aot_test_human), so AOT moves it as
//     it moves people. Its money is brought to MONEY_SPEND as credits the team
//     picked up in the last wave (BankSideCredits), and it buys every body
//     upgrade it can. TF2 sets each player's money again at a round start
//     (starting money plus picked up credits less spent ones), so money only
//     written to the player would be gone, as it is after any lost wave;
//  2. an admin switches the side (sm_aot_side). AOT waits for its moment
//     between waves, moves the humans and restarts the round at the wave;
//  3. the stand-in readies up and the next wave's robots are watched from the
//     wave's start, for SIDE_WATCH seconds: their team, and whose spawn room
//     is nearest to where each one spawned. A wave can send all it has at once
//     and nothing more for a minute (koth_viaduct's last one).
//   [HOSTCHECK] SIDESWITCH map=<map> from=<team> to=<team: AOT's humans now>
//               took=<s from the command to the new round> moved=<0|1: AOT
//               put the stand-in on the new side> wave=<before>/<after>
//               money=<before>/<after> speed=<before>/<after> bought=<n>
//               began=<0|1: the next wave started> robots=<spawned>
//               robot_team=<on the robots' team> own_room=<nearest spawn room
//               is the robots' team's> ok=<0|1>
// ok: the side changed, AOT moved the stand-in, the wave, the money and the
// upgraded speed stayed, and the next wave's robots spawned on their team,
// each nearer a spawn room of its own team.
// Included from aot_host_check.sp after money.inc.

#define SIDE_WAIT 60
#define SIDE_SETTLE 3
#define SIDE_READY_WAIT 30
#define SIDE_WATCH 25
#define SIDE_SPAWN_READ 0.3

// 0 not run, 1 banked and buying, 2 asked, 3 the new round, 4 ready-up,
// 5 watch, 6 done.
int g_SideStep;
int g_SideTicks;
int g_SideFrom;
int g_SideTo;
int g_SideTook = -1;
int g_SideMoved;
int g_SideWave[2];
int g_SideMoney[2];
float g_SideSpeed[2];
int g_SideBought;
bool g_SideRestarted;
bool g_SideBegan;
int g_SideRobots;
int g_SideRobotTeam;
int g_SideOwnRoom;

void ResetSide()
{
    static bool hooked = false;
    if (!hooked)
    {
        hooked = true;
        HookEvent("teamplay_round_start", Event_SideRoundStart, EventHookMode_PostNoCopy);
        HookEvent("mvm_begin_wave", Event_SideBegin, EventHookMode_PostNoCopy);
        HookEvent("player_spawn", Event_SideSpawn);
    }
    g_SideStep = 0;
}

public void Event_SideRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    if (g_SideStep == 2)
    {
        g_SideRestarted = true;
    }
}

public void Event_SideBegin(Event event, const char[] name, bool dontBroadcast)
{
    if (g_SideStep == 4)
    {
        g_SideBegan = true;
    }
}

// From the wave's start, which comes up to a second before step 5.
bool IsSideWatching()
{
    return g_SideBegan && (g_SideStep == 4 || g_SideStep == 5);
}

// A robot of the watched wave. TF2 spawns every robot on BLU and AOT moves
// those of RED at once, so its team, and the team of the spawn room nearest
// to it, are read a moment later.
public void Event_SideSpawn(Event event, const char[] name, bool dontBroadcast)
{
    int userId = event.GetInt("userid");
    int client = GetClientOfUserId(userId);
    if (IsSideWatching() && client > 0 && IsFakeClient(client) && AOT_IsMissionBot(client))
    {
        CreateTimer(SIDE_SPAWN_READ, Timer_SideSpawn, userId, TIMER_FLAG_NO_MAPCHANGE);
    }
}

public Action Timer_SideSpawn(Handle timer, int userId)
{
    int client = GetClientOfUserId(userId);
    if (!IsSideWatching() || client <= 0 || !IsClientInGame(client) || !IsPlayerAlive(client) || !AOT_IsMissionBot(client))
    {
        return Plugin_Stop;
    }
    int team = GetClientTeam(client);
    int robots = g_SideTo == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
    float at[3];
    GetClientAbsOrigin(client, at);
    g_SideRobots++;
    g_SideRobotTeam += team == robots ? 1 : 0;
    g_SideOwnRoom += NearestSpawnRoomTeam(at) == robots ? 1 : 0;
    return Plugin_Stop;
}

// The team of the func_respawnroom nearest to the point, by the distance to
// its box; 0 on a map without one.
int NearestSpawnRoomTeam(const float point[3])
{
    int best = 0;
    float bestDistance = -1.0;
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "func_respawnroom")) != -1)
    {
        int team = GetEntProp(entity, Prop_Send, "m_iTeamNum");
        if (team < view_as<int>(TFTeam_Red))
        {
            continue;
        }
        float origin[3];
        float mins[3];
        float maxs[3];
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
        GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
        GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
        float squared = 0.0;
        for (int axis = 0; axis < 3; axis++)
        {
            float low = origin[axis] + mins[axis];
            float high = origin[axis] + maxs[axis];
            float off = point[axis] < low ? low - point[axis] : (point[axis] > high ? point[axis] - high : 0.0);
            squared += off * off;
        }
        if (bestDistance < 0.0 || squared < bestDistance)
        {
            bestDistance = squared;
            best = team;
        }
    }
    return best;
}

// The stand-in the side check follows (userid).
int g_SideUser;

// The stand-in gets the sum TF2 gives a human who joins RED (starting money
// plus picked up credits less spent ones; GetTeamAssignmentOverride), so what
// is banked next brings TF2's own sum to MONEY_SPEND. On RED it stays where it
// is; on BLU it stops on RED for an instant, as AOT's humans do
// (GiveAotRedWallet, SetAotClientTeam).
void GiveSideWallet(int standIn)
{
    ConVar size = FindConVar("tf_mvm_defenders_team_size");
    int was = size.IntValue;
    size.SetInt(MaxClients, false, false);
    ChangeClientTeam(standIn, view_as<int>(TFTeam_Red));
    size.SetInt(was, false, false);
    if (HumanSide() == view_as<int>(TFTeam_Blue))
    {
        GameRules_SetProp("m_bPlayingMannVsMachine", 0);
        ChangeClientTeam(standIn, view_as<int>(TFTeam_Blue));
        GameRules_SetProp("m_bPlayingMannVsMachine", 1);
        TF2_SetPlayerClass(standIn, TFClass_Soldier, false, true);
        TF2_RespawnPlayer(standIn);
    }
}

// The team picked up this many more credits in the last wave, where TF2 counts
// a pickup between waves (the stats' previous wave). AOT pays BLU's humans the
// same on its next tick (blu_cash.inc). False when the stats are not there.
bool BankSideCredits(int amount)
{
    int stats = FindEntityByClassname(-1, "tf_mann_vs_machine_stats");
    int table = FindSendPropInfo("CMannVsMachineStats", "m_previousWaveStats");
    int acquired = -1;
    FindSendPropInfo("CMannVsMachineStats", "nCreditsAcquired", _, _, acquired);
    if (stats == -1 || table <= 0 || acquired < 0)
    {
        return false;
    }
    int at = table + acquired;
    SetEntData(stats, at, GetEntData(stats, at, 4) + amount, 4, true);
    return true;
}

// From LeaveMap: true while the side check runs; it calls LeaveMap again.
bool StartSideSwitch()
{
    if (g_SideStep != 0 || !FindCommandLineParam("-aot_host_check_side"))
    {
        return g_SideStep >= 1 && g_SideStep < 6;
    }
    g_SideStep = 6;
    int standIn = StandInAlive();
    if (standIn <= 0)
    {
        return false;
    }
    g_SideUser = GetClientUserId(standIn);
    ServerCommand("aot_test_human #%d 1", g_SideUser);
    ServerExecute();
    g_SideFrom = HumanSide();
    g_SideTo = g_SideFrom == view_as<int>(TFTeam_Blue) ? view_as<int>(TFTeam_Red) : view_as<int>(TFTeam_Blue);
    g_SideTook = -1;
    g_SideMoved = 0;
    g_SideRestarted = false;
    g_SideBegan = false;
    g_SideRobots = 0;
    g_SideRobotTeam = 0;
    g_SideOwnRoom = 0;
    g_SideWave[0] = WaveNow();
    g_SideWave[1] = -1;
    g_SideMoney[1] = -1;
    g_SideSpeed[1] = -1.0;
    g_SideMoney[0] = -1;
    g_SideSpeed[0] = -1.0;
    g_SideBought = 0;
    GiveSideWallet(standIn);
    if (!BankSideCredits(MONEY_SPEND - GetEntProp(standIn, Prop_Send, "m_nCurrency")))
    {
        PrintToServer("[HOSTCHECK] the side check found no MvM stats to put credits in");
    }
    g_SideStep = 1;
    g_SideTicks = 0;
    CreateTimer(1.0, Timer_Side, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
    return true;
}

public Action Timer_Side(Handle timer)
{
    g_SideTicks++;
    int standIn = GetClientOfUserId(g_SideUser);
    bool here = standIn > 0 && IsClientInGame(standIn);
    switch (g_SideStep)
    {
        case 1:
        {
            if (!here)
            {
                return EndSideSwitch();
            }
            if (g_SideTicks < SIDE_SETTLE)
            {
                // AOT pays a BLU stand-in the banked credits.
                return Plugin_Continue;
            }
            if (g_SideTicks == SIDE_SETTLE)
            {
                g_SideBought = BuyUpgrades(StandInAlive());
                return Plugin_Continue;
            }
            // The upgrades took effect: what the switch has to keep.
            g_SideMoney[0] = GetEntProp(standIn, Prop_Send, "m_nCurrency");
            g_SideSpeed[0] = GetEntPropFloat(standIn, Prop_Send, "m_flMaxspeed");
            ServerCommand("sm_aot_side %s", g_SideTo == view_as<int>(TFTeam_Blue) ? "blu" : "red");
            g_SideStep = 2;
            g_SideTicks = 0;
        }
        case 2:
        {
            if (g_SideRestarted && HumanSide() == g_SideTo)
            {
                g_SideTook = g_SideTicks;
                // Read before anything of this check puts it on a team itself.
                g_SideMoved = here && GetClientTeam(standIn) == g_SideTo ? 1 : 0;
                g_SideStep = 3;
                g_SideTicks = 0;
            }
            else if (g_SideTicks >= SIDE_WAIT)
            {
                return EndSideSwitch();
            }
        }
        case 3:
        {
            if (here && !IsPlayerAlive(standIn))
            {
                TF2_RespawnPlayer(standIn);
            }
            if (g_SideTicks >= SIDE_SETTLE && here)
            {
                g_SideWave[1] = WaveNow();
                g_SideMoney[1] = GetEntProp(standIn, Prop_Send, "m_nCurrency");
                g_SideSpeed[1] = GetEntPropFloat(standIn, Prop_Send, "m_flMaxspeed");
                g_SideStep = 4;
                g_SideTicks = 0;
            }
            else if (g_SideTicks >= SIDE_WAIT)
            {
                return EndSideSwitch();
            }
        }
        case 4:
        {
            if (g_SideBegan)
            {
                g_SideStep = 5;
                g_SideTicks = 0;
            }
            else if (g_SideTicks >= SIDE_WAIT)
            {
                return EndSideSwitch();
            }
            else if (here && g_SideTicks % 3 == 1)
            {
                if (!IsPlayerAlive(standIn))
                {
                    TF2_RespawnPlayer(standIn);
                }
                FakeClientCommand(standIn, "tournament_player_readystate 1");
            }
            if (g_SideTicks == SIDE_READY_WAIT)
            {
                // As WaitForWave does when TF2 starts no countdown.
                GameRules_SetPropFloat("m_flRestartRoundTime", GetGameTime());
            }
        }
        case 5:
        {
            if (g_SideTicks >= SIDE_WATCH)
            {
                return EndSideSwitch();
            }
        }
        default:
        {
            return Plugin_Stop;
        }
    }
    return Plugin_Continue;
}

Action EndSideSwitch()
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    bool kept = g_SideWave[1] == g_SideWave[0] && g_SideMoney[1] == g_SideMoney[0] && FloatAbs(g_SideSpeed[1] - g_SideSpeed[0]) < 0.5;
    bool robots = g_SideRobots > 0 && g_SideRobotTeam == g_SideRobots && g_SideOwnRoom == g_SideRobots;
    bool ok = HumanSide() == g_SideTo && g_SideMoved == 1 && g_SideBought > 0 && kept && g_SideBegan && robots;
    PrintToServer("[HOSTCHECK] SIDESWITCH map=%s from=%d to=%d took=%d moved=%d wave=%d/%d money=%d/%d speed=%.0f/%.0f bought=%d began=%d robots=%d robot_team=%d own_room=%d ok=%d",
        map, g_SideFrom, HumanSide(), g_SideTook, g_SideMoved, g_SideWave[0], g_SideWave[1], g_SideMoney[0], g_SideMoney[1],
        g_SideSpeed[0], g_SideSpeed[1], g_SideBought, g_SideBegan, g_SideRobots, g_SideRobotTeam, g_SideOwnRoom, ok);
    g_SideStep = 6;
    LeaveMap();
    return Plugin_Stop;
}
