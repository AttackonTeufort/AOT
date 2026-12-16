// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_BOSS_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_BOSS_INCLUDED

// The AOT host check: a boss fight (github.com/AttackonTeufort/AOT/issues/13).
// Only on a server started with -aot_host_check_boss (host-check.ts does that
// when AOT_CHECK_BOSS is set): it takes one to three minutes a map. It loads a
// mission whose wave BOSS_WAVE opens with one boss (Peak Performance, wave 6:
// a 35,000 health giant Pyro alone, then its escort), jumps to that wave as an
// admin would and starts it. The boss must come on the robots' side, as a
// giant, with TF2's boss health bar and the health its mission gives it. It is
// watched for BOSS_WATCH seconds, then the stand-in takes a part of its health
// and at last all of it.
//   [HOSTCHECK] BOSS map=<map> came=<0|1> robot_team=<0|1 on the robots' side>
//               giant=<0|1> bar=<0|1> health=<as it came> moved=<farthest in
//               the watch> hit=<health the test hit took> died=<0|1>
//               after=<robots seen alive after it died>
//               going=<0|1 the wave still ran when the line was printed>
// Included from tank.inc; LeaveMap starts it after the Tank.

#define BOSS_MISSION "adv_peak_performance"
#define BOSS_WAVE 6
#define BOSS_LOAD 8
#define BOSS_WAIT_MOST 150
#define BOSS_WATCH 30
// Damage of the test hit, then the seconds the boss gets to die and the wave to go on.
#define BOSS_HIT 1000.0
#define BOSS_AFTER 60

// 0 not run, 1 running, 2 done.
int g_BossState;
int g_BossTicks;
int g_BossCameAt;
int g_BossUser;
int g_BossHealth;
int g_BossHit;
int g_BossRobotsAfter;
bool g_BossSide;
bool g_BossGiant;
bool g_BossBar;
bool g_BossDied;
float g_BossFrom[3];
float g_BossMoved;
char g_BossOwnMission[AOT_MAX_MISSION];

void ResetBoss()
{
    g_BossState = 0;
}

// From LeaveMap: true while the fight is on; it calls LeaveMap again.
bool StartBoss()
{
    if (g_BossState != 0 || !FindCommandLineParam("-aot_host_check_boss"))
    {
        return g_BossState == 1;
    }
    g_BossState = 2;
    if (StandIn() <= 0 || !AOT_GetMission(g_BossOwnMission, sizeof(g_BossOwnMission)) || !AOT_LoadMission(BOSS_MISSION))
    {
        return false;
    }
    g_BossState = 1;
    g_BossTicks = 0;
    g_BossCameAt = 0;
    g_BossUser = 0;
    g_BossHealth = 0;
    g_BossHit = 0;
    g_BossRobotsAfter = 0;
    g_BossSide = false;
    g_BossGiant = false;
    g_BossBar = false;
    g_BossDied = false;
    g_BossMoved = 0.0;
    CreateTimer(1.0, Timer_Boss, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
    return true;
}

// A living mission robot with the boss health bar, or with the least health a
// boss has here: one that came without its bar is found too.
int FindBoss()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client)
            && (GetEntProp(client, Prop_Send, "m_bUseBossHealthBar") || GetClientHealth(client) >= 20000))
        {
            return client;
        }
    }
    return 0;
}

public Action Timer_Boss(Handle timer)
{
    int standIn = StandIn();
    g_BossTicks++;
    if (standIn <= 0)
    {
        return ReportBoss();
    }
    if (g_BossCameAt > 0)
    {
        return FightBoss(standIn, g_BossTicks - g_BossCameAt);
    }
    if (g_BossTicks > BOSS_WAIT_MOST)
    {
        return ReportBoss();
    }
    if (g_BossTicks < BOSS_LOAD)
    {
        return Plugin_Continue;
    }
    if (g_BossTicks == BOSS_LOAD)
    {
        int flags = GetCommandFlags("tf_mvm_jump_to_wave");
        SetCommandFlags("tf_mvm_jump_to_wave", flags & ~FCVAR_CHEAT);
        ServerCommand("tf_mvm_jump_to_wave %d", BOSS_WAVE);
        ServerExecute();
        SetCommandFlags("tf_mvm_jump_to_wave", flags);
        return Plugin_Continue;
    }
    if (IsBetweenWaves())
    {
        if (g_BossTicks % 5 == 1)
        {
            StandInAlive();
            FakeClientCommand(standIn, "tournament_player_readystate 1");
        }
        return Plugin_Continue;
    }
    int boss = FindBoss();
    if (boss > 0)
    {
        g_BossCameAt = g_BossTicks;
        g_BossUser = GetClientUserId(boss);
        g_BossHealth = GetClientHealth(boss);
        g_BossSide = GetClientTeam(boss) == RobotSide();
        g_BossGiant = GetEntProp(boss, Prop_Send, "m_bIsMiniBoss") != 0;
        g_BossBar = GetEntProp(boss, Prop_Send, "m_bUseBossHealthBar") != 0;
        GetClientAbsOrigin(boss, g_BossFrom);
    }
    return Plugin_Continue;
}

// since: seconds the boss has been there.
Action FightBoss(int standIn, int since)
{
    int boss = GetClientOfUserId(g_BossUser);
    bool alive = boss > 0 && IsClientInGame(boss) && IsPlayerAlive(boss) && AOT_IsMissionBot(boss);
    if (since <= BOSS_WATCH)
    {
        if (alive)
        {
            float now[3];
            GetClientAbsOrigin(boss, now);
            float moved = GetVectorDistance(now, g_BossFrom);
            g_BossMoved = moved > g_BossMoved ? moved : g_BossMoved;
        }
        return Plugin_Continue;
    }
    if (alive && !g_BossDied)
    {
        int before = GetClientHealth(boss);
        // The first hit shows that it can be hurt; the next ones end it.
        float damage = g_BossHit == 0 ? BOSS_HIT : float(before + 100000);
        SDKHooks_TakeDamage(boss, standIn, standIn, damage, DMG_BULLET);
        if (g_BossHit == 0 && IsPlayerAlive(boss))
        {
            g_BossHit = before - GetClientHealth(boss);
        }
        return since > BOSS_WATCH + BOSS_AFTER ? ReportBoss() : Plugin_Continue;
    }
    g_BossDied = true;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client))
        {
            g_BossRobotsAfter++;
        }
    }
    return g_BossRobotsAfter > 0 || since > BOSS_WATCH + BOSS_AFTER ? ReportBoss() : Plugin_Continue;
}

// The line, then the map's own mission again.
Action ReportBoss()
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[HOSTCHECK] BOSS map=%s came=%d robot_team=%d giant=%d bar=%d health=%d moved=%.0f hit=%d died=%d after=%d going=%d",
        map, g_BossCameAt > 0, g_BossSide, g_BossGiant, g_BossBar, g_BossHealth, g_BossMoved, g_BossHit, g_BossDied, g_BossRobotsAfter, !IsBetweenWaves());
    AOT_LoadMission(g_BossOwnMission);
    CreateTimer(float(BOSS_LOAD), Timer_BossLeave, _, TIMER_FLAG_NO_MAPCHANGE);
    return Plugin_Stop;
}

public Action Timer_BossLeave(Handle timer)
{
    g_BossState = 2;
    LeaveMap();
    return Plugin_Stop;
}
