// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_REQUIRED_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_REQUIRED_INCLUDED

// The AOT host check: the last robot a wave needs dies while the humans, on
// BLU, still have their objective to take (AOT's wave_end.inc, #101). TF2 then
// kills BLU's players on every tick, for as long as a support robot keeps the
// wave open. Only when wave 1 has support robots: before the objective step
// the stand-in kills every robot but the support ones, up to REQUIRED_KILL
// seconds, until AOT's aot_wave_kill trace or a death of the stand-in by the
// world says that TF2 has come to it. Then it lives, or not, for
// REQUIRED_WATCH seconds, and takes the objective as always. When no robot the
// wave waits for has come for REQUIRED_STALL seconds, the support robots die
// too, as in a real fight, and TF2 says for a moment why its next group waits.
// The robots of a wave can take longer to come than BLU's clock runs (cp_cloak
// has 120 seconds), and this step is not about the clock (walk.inc is): it is
// kept at REQUIRED_CLOCK seconds or more while the stand-in kills.
// When no support robot is left at the end, the wave is won at once (watch=0).
// With the humans on RED the world must not kill the stand-in in the whole
// play either.
//   [HOSTCHECK] SPARED map=<map> support=<0|1: wave 1 has support robots>
//               seen=<0|1: AOT's trace came> alive=<seconds the stand-in was
//               alive of the watch> watch=<seconds watched> died=<deaths by the world or
//               its own hand, in this step on BLU and in the play on RED>
//               left=<robots alive when the watch began> attack=<0|1>
// Included from play.inc.

#define REQUIRED_KILL 240
#define REQUIRED_WATCH 20
#define REQUIRED_STALL 15
#define REQUIRED_STALL_SAY 3
#define REQUIRED_CLOCK 120
#define REQUIRED_ICON_NORMAL 1
#define REQUIRED_ICON_SUPPORT 2

bool g_RequiredHooked;
bool g_RequiredSupport;
bool g_RequiredSeen;
bool g_RequiredCounting;
int g_RequiredTicks;
int g_RequiredIdle;
int g_RequiredWatched;
int g_RequiredAlive;
int g_RequiredDied;
int g_RequiredLeft;

void ResetRequired()
{
    if (!g_RequiredHooked)
    {
        g_RequiredHooked = true;
        HookEvent("player_death", Event_RequiredDeath);
    }
    g_RequiredSupport = false;
    g_RequiredSeen = false;
    g_RequiredCounting = false;
    g_RequiredTicks = 0;
    g_RequiredIdle = 0;
    g_RequiredWatched = 0;
    g_RequiredAlive = 0;
    g_RequiredDied = 0;
    g_RequiredLeft = 0;
}

// The play begins: what wave 1 has, and on RED the count for all of it.
void StartRequired()
{
    char none[1];
    int flags = RequiredIconFlags(none);
    g_RequiredSupport = (flags & REQUIRED_ICON_SUPPORT) != 0;
    g_RequiredCounting = !IsAttackMode();
}

public void Event_RequiredDeath(Event event, const char[] name, bool dontBroadcast)
{
    int victim = GetClientOfUserId(event.GetInt("userid"));
    int attacker = GetClientOfUserId(event.GetInt("attacker"));
    if (g_RequiredCounting && victim > 0 && victim == GetClientOfUserId(g_StandIn) && (attacker == 0 || attacker == victim))
    {
        g_RequiredDied++;
    }
}

void RequiredSawTrace(const char[] kind)
{
    g_RequiredSeen = g_RequiredSeen || StrEqual(kind, "aot_wave_kill");
}

// One second of the step. False when it is over, or there is none.
bool RequiredTick(int standIn)
{
    if (!g_RequiredSupport || g_WaveWon)
    {
        g_RequiredCounting = false;
        return false;
    }
    if (standIn <= 0 || GameRules_GetRoundState() != RoundState_RoundRunning)
    {
        return ++g_RequiredTicks < REQUIRED_KILL;
    }
    g_RequiredCounting = true;
    if (!g_RequiredSeen && g_RequiredDied == 0)
    {
        if (++g_RequiredTicks >= REQUIRED_KILL)
        {
            g_RequiredCounting = false;
            return false;
        }
        if (!IsPlayerAlive(standIn))
        {
            TF2_RespawnPlayer(standIn);
        }
        HoldRequiredClock();
        KillRequired(standIn);
        return true;
    }
    if (g_RequiredWatched == 0)
    {
        g_RequiredLeft = CountRequiredLeft();
    }
    g_RequiredWatched++;
    if (IsPlayerAlive(standIn))
    {
        g_RequiredAlive++;
    }
    else
    {
        TF2_RespawnPlayer(standIn);
    }
    if (g_RequiredWatched >= REQUIRED_WATCH)
    {
        g_RequiredCounting = false;
        return false;
    }
    return true;
}

// The clock that loses the wave for BLU has REQUIRED_CLOCK seconds left again.
void HoldRequiredClock()
{
    if (!IsAttackMode())
    {
        return;
    }
    int timer = GameRules_GetProp("m_bPlayingKoth") ? GameRules_GetPropEnt("m_hRedKothTimer") : FindShownTimer();
    if (timer > MaxClients && IsValidEntity(timer) && TimerLeft(timer) < float(REQUIRED_CLOCK))
    {
        SetVariantInt(REQUIRED_CLOCK);
        AcceptEntityInput(timer, "SetTime");
    }
}

// TF2 says why no robot comes. Its cvar is a cheat: a console command cannot
// set it here, a plugin can.
void SayWhyNoRobotComes(bool say)
{
    ConVar debugging = FindConVar("tf_populator_debug");
    if (debugging != null)
    {
        debugging.BoolValue = say;
    }
    ServerCommand("developer %d", say ? 1 : 0);
}

// One second of killing the robots the wave waits for.
void KillRequired(int standIn)
{
    int killed = g_Killed;
    KillRobots(standIn, true);
    g_RequiredIdle = g_Killed > killed ? 0 : g_RequiredIdle + 1;
    if (g_RequiredIdle == REQUIRED_STALL)
    {
        SayWhyNoRobotComes(true);
    }
    else if (g_RequiredIdle == REQUIRED_STALL + REQUIRED_STALL_SAY)
    {
        SayWhyNoRobotComes(false);
        PrintToServer("[HOSTCHECK] STALL killed=%d support=%d", g_Killed, CountRequiredLeft());
        KillRobots(standIn);
        g_RequiredIdle = 0;
    }
}

int CountRequiredLeft()
{
    int left = 0;
    for (int client = 1; client <= MaxClients; client++)
    {
        left += IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client) ? 1 : 0;
    }
    return left;
}

// A robot the wave does not wait for: its icon is only a support one.
bool IsSupportRobot(int client)
{
    char icon[64];
    GetEntPropString(client, Prop_Send, "m_iszClassIcon", icon, sizeof(icon));
    int flags = icon[0] != '\0' ? RequiredIconFlags(icon) : 0;
    return (flags & REQUIRED_ICON_SUPPORT) != 0 && (flags & REQUIRED_ICON_NORMAL) == 0;
}

// The flags of every wave icon with this name, or of all of them for "".
int RequiredIconFlags(const char[] icon)
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    int all = 0;
    char name[64];
    for (int half = 0; resource != -1 && half < 2; half++)
    {
        char flags[48];
        char names[48];
        strcopy(flags, sizeof(flags), half == 0 ? "m_nMannVsMachineWaveClassFlags" : "m_nMannVsMachineWaveClassFlags2");
        strcopy(names, sizeof(names), half == 0 ? "m_iszMannVsMachineWaveClassNames" : "m_iszMannVsMachineWaveClassNames2");
        int size = GetEntPropArraySize(resource, Prop_Send, flags);
        for (int i = 0; i < size; i++)
        {
            GetEntPropString(resource, Prop_Send, names, name, sizeof(name), i);
            if (name[0] != '\0' && (icon[0] == '\0' || StrEqual(name, icon, false)))
            {
                all |= GetEntProp(resource, Prop_Send, flags, _, i);
            }
        }
    }
    return all;
}

void PrintRequired(const char[] map)
{
    PrintToServer("[HOSTCHECK] SPARED map=%s support=%d seen=%d alive=%d watch=%d died=%d left=%d attack=%d",
        map, g_RequiredSupport, g_RequiredSeen, g_RequiredAlive, g_RequiredWatched, g_RequiredDied, g_RequiredLeft, IsAttackMode());
}
