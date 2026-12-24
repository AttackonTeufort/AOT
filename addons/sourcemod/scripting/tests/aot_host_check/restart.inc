// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_RESTART_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_RESTART_INCLUDED

// The AOT host check: the running wave restarted (AOT_RestartWave and
// sm_aot_restart_wave), in wave 2 of the play (play.inc).
//  1. Between waves: the native is called once and must do nothing. The
//     wave number, the stand-in's money and speed, the carts, the points'
//     owners and the flags' places are noted until wave 2 begins.
//  2. In wave 2: the stand-in buys upgrades, one of the defenders' points
//     changes hands (not the last one, which would end the wave), and
//     somebody takes an intel. RESTART_MESS seconds later the wave is
//     restarted, by the native with the humans on RED and by the command with
//     the humans on BLU.
//  3. Once the wave waits for its ready-up again, everything is compared:
//   [HOSTCHECK] RESTART map=<map> by=<native|command> early=<the call between
//               waves> called=<the call in the wave> again=<a second call>
//               wave=<before>/<after> money=<before>/<in the wave>/<after>
//               speed=<before>/<in the wave>/<after> cart=<units moved in the
//               wave>/<units from where it was> points=<changed>/<still
//               changed> flags=<moved>/<still moved> failed=<mvm_wave_failed
//               events> won=<waves won since> ok=<0|1> late=<money TF2 paid
//               after the wave was back, which the money after leaves out>
// Included from play.inc.

#define RESTART_MESS 8
#define RESTART_WAIT 45
// Seconds for the next wave to begin when wave 2 is over already.
#define RESTART_NEXT 90
#define RESTART_MAX 16
#define RESTART_NEAR 64.0

// 0 not started, 1 noting between waves, 2 in the wave, 3 restarted, 4 done.
int g_RestartStep;
int g_RestartTicks;
int g_RestartWaited;
// The wave to restart was over before that once already.
bool g_RestartLost;
// The stand-in had the money from before the wave again.
bool g_RestartPaid;
int g_RestartEarly;
int g_RestartCalled;
int g_RestartAgain;
int g_RestartFailed;
int g_RestartWon;
int g_RestartWave;
int g_RestartMoney[2];
float g_RestartSpeed[2];
int g_RestartEnt[3][RESTART_MAX];
float g_RestartAt[2][RESTART_MAX][3];
// The intel stood at its place when it was noted (m_nFlagStatus 0): one that a
// robot of wave 1 left lying somewhere is only looked at for being home again.
bool g_RestartHome[RESTART_MAX];
int g_RestartOwner[RESTART_MAX];
int g_RestartMoved[3];
bool g_RestartHooked;

void ResetRestart()
{
    if (!g_RestartHooked)
    {
        g_RestartHooked = true;
        HookEvent("mvm_wave_failed", Event_RestartFailed, EventHookMode_PostNoCopy);
        HookEvent("mvm_wave_complete", Event_RestartWon, EventHookMode_PostNoCopy);
    }
    g_RestartStep = 0;
    g_RestartWaited = 0;
    g_RestartLost = false;
    g_RestartPaid = false;
    g_RestartFailed = 0;
    g_RestartWon = 0;
    g_RestartCalled = -1;
    g_RestartAgain = -1;
}

public void Event_RestartFailed(Event event, const char[] name, bool dontBroadcast)
{
    g_RestartFailed++;
}

public void Event_RestartWon(Event event, const char[] name, bool dontBroadcast)
{
    g_RestartWon++;
}

int WaveNow()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    return resource == -1 ? 0 : GetEntProp(resource, Prop_Send, "m_nMannVsMachineWaveCount");
}

bool IsBetweenWaves()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    return resource != -1 && GetEntProp(resource, Prop_Send, "m_bMannVsMachineBetweenWaves") != 0;
}

// The map's carts (0) and team flags (1) by place, points (2) by owner. A
// full map reset makes some of them again, so they are matched by their place
// in the list, which the map's own entity order gives.
static const char g_RestartKinds[][] = {"func_tracktrain*", "item_teamflag", "team_control_point"};

int ListRestartEnts(int kind, int[] list)
{
    int count = 0;
    int entity = -1;
    while (count < RESTART_MAX && (entity = FindEntityByClassname(entity, g_RestartKinds[kind])) != -1)
    {
        if (kind == 1 && GetEntProp(entity, Prop_Send, "m_nType") != 0)
        {
            continue;
        }
        if (kind == 0 && !IsWatchedTrain(entity))
        {
            continue;
        }
        list[count++] = entity;
    }
    return count;
}

// A cart the round follows: its watcher is on and knows where the track ends
// (goal_node). Other trains are the map's scenery, which drives on its own
// (koth_overcast_final's boat, cp_snowplow's train, whose watcher only makes
// it glow and which leaves by itself when the setup ends).
bool IsWatchedTrain(int train)
{
    char name[64];
    char watched[64];
    char goal[64];
    GetEntPropString(train, Prop_Data, "m_iName", name, sizeof(name));
    int watcher = -1;
    while (name[0] != '\0' && (watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (HasEntProp(watcher, Prop_Data, "m_bDisabled") && GetEntProp(watcher, Prop_Data, "m_bDisabled"))
        {
            continue;
        }
        GetEntPropString(watcher, Prop_Data, "m_iszTrain", watched, sizeof(watched));
        GetEntPropString(watcher, Prop_Data, "m_iszGoalNode", goal, sizeof(goal));
        if (goal[0] != '\0' && StrEqual(name, watched, false))
        {
            return true;
        }
    }
    return false;
}

// Without a speed boost a map or a spell gave for some seconds: that is no
// upgrade.
float StandInSpeed(int standIn)
{
    TF2_RemoveCondition(standIn, TFCond_SpeedBuffAlly);
    TF2_RemoveCondition(standIn, TFCond_HalloweenSpeedBoost);
    return GetEntPropFloat(standIn, Prop_Send, "m_flMaxspeed");
}

void NoteRestartState(int standIn)
{
    g_RestartWave = WaveNow();
    g_RestartMoney[0] = StandInMoney();
    g_RestartSpeed[0] = standIn > 0 ? StandInSpeed(standIn) : 0.0;
    for (int kind = 0; kind < 3; kind++)
    {
        int list[RESTART_MAX];
        int count = ListRestartEnts(kind, list);
        for (int i = 0; i < RESTART_MAX; i++)
        {
            g_RestartEnt[kind][i] = i < count ? GetEntProp(list[i], Prop_Data, "m_iHammerID") : -1;
            if (i < count && kind < 2)
            {
                GetEntPropVector(list[i], Prop_Data, "m_vecAbsOrigin", g_RestartAt[kind][i]);
                if (kind == 1)
                {
                    g_RestartHome[i] = IsRestartFlagHome(list[i]);
                }
            }
            else if (i < count)
            {
                g_RestartOwner[i] = GetEntProp(list[i], Prop_Send, "m_iTeamNum");
            }
        }
    }
}

// At home, or held there by AOT as a dropped one that does not go home for
// minutes (aot/red_intel.inc), so robots may take it.
bool IsRestartFlagHome(int flag)
{
    int status = GetEntProp(flag, Prop_Send, "m_nFlagStatus");
    return status == 0 || (status == 2 && GetEntPropFloat(flag, Prop_Send, "m_flResetTime") - GetGameTime() > 120.0);
}

// How far the furthest cart is from where it was (0), how many flags are not
// where they were (1), how many points have another owner (2).
int MeasureRestart(int kind)
{
    int list[RESTART_MAX];
    int count = ListRestartEnts(kind, list);
    int result = 0;
    for (int i = 0; i < count; i++)
    {
        int id = GetEntProp(list[i], Prop_Data, "m_iHammerID");
        // Landfall's and Snowfall's two intels share one number, so the second
        // of a number is compared with the second.
        int copies = 0;
        for (int before = 0; before < i; before++)
        {
            copies += GetEntProp(list[before], Prop_Data, "m_iHammerID") == id ? 1 : 0;
        }
        int at = 0;
        while (at < RESTART_MAX && (g_RestartEnt[kind][at] != id || copies-- > 0))
        {
            at++;
        }
        if (at == RESTART_MAX)
        {
            continue;
        }
        if (kind == 2)
        {
            result += GetEntProp(list[i], Prop_Send, "m_iTeamNum") != g_RestartOwner[at] ? 1 : 0;
            continue;
        }
        float now[3];
        GetEntPropVector(list[i], Prop_Data, "m_vecAbsOrigin", now);
        float gap = GetVectorDistance(now, g_RestartAt[kind][at]);
        if (kind == 0)
        {
            result = RoundToFloor(gap) > result ? RoundToFloor(gap) : result;
        }
        else if (!IsRestartFlagHome(list[i]) || (g_RestartHome[at] && gap > RESTART_NEAR))
        {
            result++;
            PrintToServer("[HOSTCHECK] RESTART-FLAG id=%d step=%d home=%d status=%d team=%d off=%.0f at=%.0f,%.0f,%.0f", id, g_RestartStep, g_RestartHome[at],
                GetEntProp(list[i], Prop_Send, "m_nFlagStatus"), GetEntProp(list[i], Prop_Send, "m_iTeamNum"), gap, now[0], now[1], now[2]);
        }
    }
    return result;
}

// A point of the defenders that is not their base, nor the end of the
// attackers' own track in a cart race, taken by the attackers; an
// intel carried off: the robots' by the stand-in, the humans' by a robot.
void MessUpWave(int standIn)
{
    BuyUpgrades(standIn);
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    int attackers = DefendSide() == view_as<int>(TFTeam_Red) ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red);
    int base = resource != -1 ? GetEntProp(resource, Prop_Send, "m_iBaseControlPoints", _, DefendSide()) : -1;
    int point = -1;
    // On King of the Hill and Arena one point ends the wave, also where the map
    // has more of them (arena_byre has two).
    bool several = resource != -1 && GetEntProp(resource, Prop_Send, "m_iNumControlPoints") > 1 && FindEntityByClassname(-1, "tf_logic_arena") == -1;
    while (several && !GameRules_GetProp("m_bPlayingKoth") && (point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        if (GetEntProp(point, Prop_Data, "m_iPointIndex") != base && GetEntProp(point, Prop_Send, "m_iTeamNum") != attackers
            && (base >= 0 || !IsTrackEndOf(point, attackers)))
        {
            SetVariantInt(attackers);
            AcceptEntityInput(point, "SetOwner", standIn, standIn);
            break;
        }
    }
    int carrier = IsAttackMode() ? standIn : 0;
    for (int client = 1; carrier == 0 && client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client) && GetClientTeam(client) == attackers)
        {
            carrier = client;
        }
    }
    int flag = -1;
    while (carrier > 0 && (flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        if (GetEntProp(flag, Prop_Send, "m_nType") == 0 && GetEntProp(flag, Prop_Send, "m_iTeamNum") == DefendSide() && !GetEntProp(flag, Prop_Send, "m_bDisabled"))
        {
            float at[3];
            GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", at);
            at[2] += 8.0;
            TeleportEntity(carrier, at, NULL_VECTOR, view_as<float>({0.0, 0.0, 0.0}));
            break;
        }
    }
}

// Carries it off, a second before the restart.
void CarryRestartFlags()
{
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        int owner = GetEntPropEnt(flag, Prop_Send, "m_hOwnerEntity");
        if (GetEntProp(flag, Prop_Send, "m_nType") == 0 && owner > 0 && owner <= MaxClients && IsClientInGame(owner))
        {
            float at[3];
            GetClientAbsOrigin(owner, at);
            at[2] += 80.0;
            TeleportEntity(owner, at, NULL_VECTOR, view_as<float>({0.0, 0.0, 400.0}));
        }
    }
}

// Each second once wave 1 is won. True while the restart needs the play to
// wait; wave2: wave 2 began.
bool RestartTick(int standIn, bool ready, bool wave2)
{
    if (g_RestartStep == 4 || standIn <= 0)
    {
        return false;
    }
    g_RestartTicks++;
    if (g_RestartStep <= 1)
    {
        if (IsBetweenWaves() && ready)
        {
            if (g_RestartStep == 0)
            {
                g_RestartEarly = AOT_RestartWave() ? 1 : 0;
                g_RestartStep = 1;
            }
            NoteRestartState(standIn);
        }
        if (!wave2 || g_RestartStep == 0)
        {
            return false;
        }
        if (IsBetweenWaves() || GameRules_GetRoundState() != RoundState_RoundRunning)
        {
            // The part on won waves let the robots or the stand-in finish that
            // wave (won.inc): the one that begins next is restarted.
            if (++g_RestartWaited > RESTART_NEXT)
            {
                g_RestartStep = 4;
                return false;
            }
            ReadyStandIn(standIn);
            return true;
        }
        g_RestartStep = 2;
        g_RestartTicks = 0;
        g_RestartFailed = 0;
        g_RestartWon = 0;
        MessUpWave(standIn);
        return true;
    }
    if (g_RestartStep == 2)
    {
        // The robots stood on the next point when one changed hands, and took
        // it: that wave is over before the restart, so the next one is used.
        // TF2 fires mvm_wave_failed only when the round starts again, some 5
        // seconds later, so the round tells it first (cp_powerhouse).
        if ((g_RestartFailed + g_RestartWon > 0 || GameRules_GetRoundState() != RoundState_RoundRunning) && !g_RestartLost)
        {
            g_RestartLost = true;
            g_RestartStep = 1;
            g_RestartWaited = 0;
            return true;
        }
        if (g_RestartTicks == RESTART_MESS - 1)
        {
            CarryRestartFlags();
        }
        if (g_RestartTicks >= RESTART_MESS)
        {
            g_RestartStep = 3;
            g_RestartTicks = 0;
            g_RestartMoney[1] = StandInMoney();
            g_RestartSpeed[1] = StandInSpeed(standIn);
            for (int kind = 0; kind < 3; kind++)
            {
                g_RestartMoved[kind] = MeasureRestart(kind);
            }
            if (HumanSide() == view_as<int>(TFTeam_Blue))
            {
                ServerCommand("sm_aot_restart_wave");
                ServerExecute();
            }
            else
            {
                g_RestartCalled = AOT_RestartWave() ? 1 : 0;
            }
            g_RestartAgain = AOT_RestartWave() ? 1 : 0;
        }
        return true;
    }
    // plr_yuno_rc1 pays $10 a few seconds into each round, also before wave 1,
    // so the money is looked at as soon as it is back.
    if (StandInMoney() == g_RestartMoney[0])
    {
        g_RestartPaid = true;
    }
    // Cactus Canyon's crane lifts the cart to its start some 15 seconds after
    // the round start, so a cart that is not there yet gets the whole wait.
    if (g_RestartTicks < RESTART_WAIT && (g_RestartTicks < 12 || !IsBetweenWaves() || !IsPlayerAlive(standIn) || MeasureRestart(0) >= RoundToFloor(RESTART_NEAR)))
    {
        return true;
    }
    PrintRestart(standIn);
    g_RestartStep = 4;
    return false;
}

void PrintRestart(int standIn)
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    int after[3];
    for (int kind = 0; kind < 3; kind++)
    {
        after[kind] = MeasureRestart(kind);
    }
    float speed = StandInSpeed(standIn);
    int late = g_RestartPaid ? StandInMoney() - g_RestartMoney[0] : 0;
    int money = StandInMoney() - late;
    bool ok = g_RestartEarly == 0 && g_RestartCalled != 0 && g_RestartAgain == 0 && IsBetweenWaves()
        && WaveNow() == g_RestartWave && money == g_RestartMoney[0] && FloatAbs(speed - g_RestartSpeed[0]) < 0.5
        && after[0] < RoundToFloor(RESTART_NEAR) && after[1] == 0 && after[2] == 0 && g_RestartFailed == 1 && g_RestartWon == 0;
    PrintToServer("[HOSTCHECK] RESTART map=%s by=%s early=%d called=%d again=%d wave=%d/%d money=%d/%d/%d speed=%.0f/%.0f/%.0f cart=%d/%d points=%d/%d flags=%d/%d failed=%d won=%d ok=%d late=%d",
        map, HumanSide() == view_as<int>(TFTeam_Blue) ? "command" : "native", g_RestartEarly, g_RestartCalled, g_RestartAgain,
        g_RestartWave, WaveNow(), g_RestartMoney[0], g_RestartMoney[1], money, g_RestartSpeed[0], g_RestartSpeed[1], speed,
        g_RestartMoved[0], after[0], g_RestartMoved[2], after[2], g_RestartMoved[1], after[1], g_RestartFailed, g_RestartWon, ok, late);
}
