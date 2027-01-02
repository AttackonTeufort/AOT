// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_ZI_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_ZI_INCLUDED

// Zombie Infection (#71): dead humans join the robots for the rest of the wave.
// The official mode (the map's infection/infection.nut, which AOT strips): RED
// survives, a RED player who dies turns into a zombie on BLU with melee only,
// BLU wins once everybody is infected and RED once the map's infection timer
// runs out.
// What AOT does here, with the mission's robots as the first zombies:
//   - a human killed on RED in a running wave is infected: AOT moves them to
//     BLU, the robots' side (MoveAotHumanToBlu), and they come back at once in
//     the robots' spawn (blu_spawn.inc), with the class they played. The
//     infected fight with melee only, the stock way: TF2's melee-only
//     condition, and their other weapons taken from the loadout TF2 gives
//     them. Killed again, they come back after BLU's usual wait;
//   - the last human on RED killed is every human infected: the wave is lost
//     the MvM way (AotAttackersReachedObjective, "zi"). That human stays on
//     RED;
//   - RED wins the wave when every robot is destroyed (TF2's own wave end; the
//     infected do not hold it up) or when the map's infection timer runs out
//     (goal_zi_clock.inc);
//   - when the wave ends, won or lost, and at a round start, every infected
//     human goes back to RED, alive between waves;
//   - the robots hunt the humans: the map has no objective, so the robots get
//     the usual marker on a RED player (objective.inc).
// Only with the humans defending RED in defend or mixed mode. Team mode keeps
// every human on its side and would put the infected back on RED at once
// (team_side.inc), and with the humans on BLU the robots play RED: both play
// the map as a plain map, said once per map.
// Owned by the Zombie Infection helper. Called from mode_goals.inc only on this mode.
// Included from aot.sp, after outcome.inc.

// The objective's name for outcome.inc.
#define AOT_ZI_OBJECTIVE "zi"
// A Dead Ringer's fake death is no death (TF_DEATH_FEIGN_DEATH).
#define AOT_ZI_DEATHFLAG_FEIGN 32

// This map runs Zombie Infection: TickAotZi ran since the map started.
bool g_AotZiActive;
bool g_AotZiHooked;
// By client: the userid of an infected human, 0 for none. A userid, so a
// player who leaves frees the slot for the next one.
int g_AotZiInfected[MAXPLAYERS + 1];
// AOT itself moves the infected back to RED: their deaths are no infection.
bool g_AotZiCuring;
// Humans infected in the running wave.
int g_AotZiWaveInfections;
// The map plays plain, and the log said why.
bool g_AotZiSaidPlain;
float g_NextAotZiTraceAt;

#include "goal_zi_clock.inc"

// ---- Who is infected ---------------------------------------------------------------

bool IsAotZiInfected(int client)
{
    return IsAotClient(client) && g_AotZiInfected[client] != 0 && g_AotZiInfected[client] == GetClientUserId(client);
}

// Infection plays now: an AOT map of this mode in Mann vs. Machine, the humans
// defending RED, not in team mode (see the top).
bool CanAotZiInfect()
{
    return g_AotZiActive && AreAotMapRulesWanted() && !IsAotLoadedBlu() && !IsAotTeamMode();
}

// The humans on RED but one. One without a class never spawned, so nobody can
// infect them: no survivor.
int CountAotZiSurvivors(int except)
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (client != except && IsAotHuman(client) && GetClientTeam(client) == view_as<int>(TFTeam_Red)
            && TF2_GetPlayerClass(client) != TFClass_Unknown)
        {
            count++;
        }
    }
    return count;
}

int CountAotZiInfected(bool aliveOnly)
{
    int count;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotZiInfected(client) && GetClientTeam(client) == view_as<int>(TFTeam_Blue) && (!aliveOnly || IsPlayerAlive(client)))
        {
            count++;
        }
    }
    return count;
}

int CountAotZiRobots()
{
    int count;
    int team = GetAotRobotTeam();
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotMissionBot(client) && GetClientTeam(client) == team && IsPlayerAlive(client))
        {
            count++;
        }
    }
    return count;
}

// ---- Events ------------------------------------------------------------------------

void HookAotZiEvents()
{
    if (g_AotZiHooked)
    {
        return;
    }
    g_AotZiHooked = true;
    HookEvent("player_death", OnAotZiDeath);
    HookEvent("post_inventory_application", OnAotZiInventory);
    HookEvent("mvm_begin_wave", OnAotZiWaveBegin, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", OnAotZiWaveEnd, EventHookMode_PostNoCopy);
    HookEvent("mvm_mission_complete", OnAotZiWaveEnd, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", OnAotZiWaveEnd, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_win", OnAotZiWaveEnd, EventHookMode_PostNoCopy);
    HookEvent("teamplay_round_start", OnAotZiWaveEnd, EventHookMode_PostNoCopy);
    CreateAotZiHud();
}

// A human killed on RED in a wave: infected a frame later, once TF2 is done
// with the death.
public void OnAotZiDeath(Event event, const char[] name, bool dontBroadcast)
{
    int userid = event.GetInt("userid");
    int client = GetClientOfUserId(userid);
    if (g_AotZiCuring || !IsAotHuman(client) || GetClientTeam(client) != view_as<int>(TFTeam_Red)
        || (event.GetInt("death_flags") & AOT_ZI_DEATHFLAG_FEIGN) != 0 || !IsAotWaveRunning() || g_AotObjectiveReached || !CanAotZiInfect())
    {
        return;
    }
    int attacker = GetClientOfUserId(event.GetInt("attacker"));
    AotTrace("aot_zi_death", "client=%d attacker=%d robot=%d wave=%d", client, attacker, IsAotClient(attacker) && IsAotMissionBot(attacker), GetAotWave());
    RequestFrame(Frame_AotZiInfect, userid);
}

public void Frame_AotZiInfect(any userid)
{
    int client = GetClientOfUserId(userid);
    // Still dead on RED: a move to spectator is a death too, and the wave may
    // have ended in that frame.
    if (!IsAotHuman(client) || GetClientTeam(client) != view_as<int>(TFTeam_Red) || IsPlayerAlive(client) || !IsAotWaveRunning()
        || g_AotObjectiveReached || !CanAotZiInfect())
    {
        return;
    }
    int left = CountAotZiSurvivors(client);
    if (left == 0)
    {
        LoseAotZiWave(client);
        return;
    }
    InfectAotZiHuman(client, left);
}

void InfectAotZiHuman(int client, int left)
{
    g_AotZiInfected[client] = GetClientUserId(client);
    MoveAotHumanToBlu(client, false);
    if (GetClientTeam(client) != view_as<int>(TFTeam_Blue))
    {
        g_AotZiInfected[client] = 0;
        LogError("AOT: an infected human could not join BLU on %s (team %d); they stay on RED", g_AotMap, GetClientTeam(client));
        return;
    }
    g_AotZiWaveInfections++;
    LogMessage("AOT: a human was infected in wave %d on %s and joins the robots; %d human%s left on RED", GetAotWave(), g_AotMap, left,
        left == 1 ? "" : "s");
    AotTrace("aot_zi_infect", "client=%d wave=%d team=%d red_left=%d infected=%d", client, GetAotWave(), GetClientTeam(client), left,
        CountAotZiInfected(false));
    AotChat(client, "You are infected! Fight with the robots, melee only, until the wave ends.");
    char name[AOT_SHOWN_NAME];
    GetAotShownName(client, name, sizeof(name));
    AotChatAll("%s is infected! Humans left: %d", name, left);
}

// The last human on RED was killed: every human is infected.
void LoseAotZiWave(int client)
{
    LogMessage("AOT: every human is infected in wave %d on %s (%d infected); RED loses the wave", GetAotWave(), g_AotMap, g_AotZiWaveInfections);
    AotTrace("aot_zi_lost", "client=%d wave=%d infected=%d", client, GetAotWave(), g_AotZiWaveInfections);
    AotChatAll("Every human is infected. The wave is lost!");
    AotAttackersReachedObjective(-1, -1, AOT_ZI_OBJECTIVE);
}

// The infected fight with their melee weapon alone. A moment after TF2 gave
// the loadout: the spawn that follows clears conditions and hands a Spy his
// sapper again.
public void OnAotZiInventory(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (IsAotZiInfected(client) && GetClientTeam(client) == view_as<int>(TFTeam_Blue))
    {
        CreateTimer(0.1, Timer_AotZiMelee, GetClientUserId(client), TIMER_FLAG_NO_MAPCHANGE);
    }
}

public Action Timer_AotZiMelee(Handle timer, any userid)
{
    int client = GetClientOfUserId(userid);
    if (IsAotZiInfected(client) && GetClientTeam(client) == view_as<int>(TFTeam_Blue) && IsPlayerAlive(client))
    {
        MakeAotZiMeleeOnly(client, "spawn");
    }
    return Plugin_Stop;
}

// On the tick: an infected human who lost the melee-only condition, or was
// handed a gun or a sapper again, is made melee-only again.
void KeepAotZiMelee()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotZiInfected(client) && GetClientTeam(client) == view_as<int>(TFTeam_Blue) && IsPlayerAlive(client)
            && (!TF2_IsPlayerInCondition(client, TFCond_RestrictToMelee) || GetPlayerWeaponSlot(client, TFWeaponSlot_Primary) != -1
                || GetPlayerWeaponSlot(client, TFWeaponSlot_Secondary) != -1))
        {
            MakeAotZiMeleeOnly(client, "tick");
        }
    }
}

void MakeAotZiMeleeOnly(int client, const char[] when)
{
    TF2_RemoveWeaponSlot(client, TFWeaponSlot_Primary);
    TF2_RemoveWeaponSlot(client, TFWeaponSlot_Secondary);
    // A spy's disguise kit and watch, an engineer's PDAs and toolbox.
    TF2_RemoveWeaponSlot(client, TFWeaponSlot_Grenade);
    TF2_RemoveWeaponSlot(client, TFWeaponSlot_Building);
    TF2_RemoveWeaponSlot(client, TFWeaponSlot_PDA);
    int melee = GetPlayerWeaponSlot(client, TFWeaponSlot_Melee);
    if (melee != -1)
    {
        SetEntPropEnt(client, Prop_Send, "m_hActiveWeapon", melee);
    }
    TF2_AddCondition(client, TFCond_RestrictToMelee, TFCondDuration_Infinite);
    AotTrace("aot_zi_melee", "client=%d class=%d melee=%d when=%s secondary=%d cond=%d", client, view_as<int>(TF2_GetPlayerClass(client)), melee, when,
        GetPlayerWeaponSlot(client, TFWeaponSlot_Secondary), TF2_IsPlayerInCondition(client, TFCond_RestrictToMelee));
}

public void OnAotZiWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    g_AotZiWaveInfections = 0;
    if (g_AotZiActive && CanAotZiInfect())
    {
        StartAotZiClock();
    }
}

// The wave is over, won or lost, or the round starts again.
public void OnAotZiWaveEnd(Event event, const char[] name, bool dontBroadcast)
{
    if (!g_AotZiActive)
    {
        return;
    }
    EndAotZiClock(name, g_AotZiWaveInfections);
    CureAotZiHumans(name);
}

// ---- Back to RED -------------------------------------------------------------------

void CureAotZiHumans(const char[] why)
{
    int cured;
    g_AotZiCuring = true;
    for (int client = 1; client <= MaxClients; client++)
    {
        bool infected = IsAotZiInfected(client);
        g_AotZiInfected[client] = 0;
        if (!infected || GetClientTeam(client) == view_as<int>(TFTeam_Red))
        {
            continue;
        }
        TF2_RemoveCondition(client, TFCond_RestrictToMelee);
        MoveAotHumanToRed(client, "The wave is over: you are cured and back on RED.", false);
        cured++;
        AotTrace("aot_zi_cure", "client=%d why=%s team=%d", client, why, GetClientTeam(client));
        RequestFrame(Frame_AotZiRespawnCured, GetClientUserId(client));
    }
    g_AotZiCuring = false;
    if (cured > 0)
    {
        LogMessage("AOT: %d infected human%s back on RED on %s (%s)", cured, cured == 1 ? "" : "s", g_AotMap, why);
    }
}

// Between waves the cured play at once; a lost round respawns everybody itself.
public void Frame_AotZiRespawnCured(any userid)
{
    int client = GetClientOfUserId(userid);
    RoundState state = GameRules_GetRoundState();
    if (IsAotClient(client) && GetClientTeam(client) == view_as<int>(TFTeam_Red) && !IsPlayerAlive(client)
        && TF2_GetPlayerClass(client) != TFClass_Unknown && (state == RoundState_RoundRunning || state == RoundState_BetweenRounds))
    {
        TF2_RespawnPlayer(client);
    }
}

// ---- The goal ----------------------------------------------------------------------

// The map has no place for the robots to go: they hunt the humans with the
// usual marker on a RED player (objective.inc).
bool FindAotZiGoal(float origin[3], char[] kind, int maxlen)
{
    #pragma unused origin
    #pragma unused kind
    #pragma unused maxlen
    return false;
}

// ---- The tick ----------------------------------------------------------------------

// Every AOT tick (0.5 s) while this mode's map runs: the clock, the plain-map
// notice.
void TickAotZi()
{
    g_AotZiActive = true;
    if (!g_AotRuntime || !IsAotMvmGame())
    {
        return;
    }
    HookAotZiEvents();
    if (!IsAotWaveRunning())
    {
        return;
    }
    if (!CanAotZiInfect())
    {
        SayAotZiPlain();
        return;
    }
    ForgetAotZiReturned();
    KeepAotZiMelee();
    TickAotZiClock(CountAotZiSurvivors(0));
    if (AotDue(g_NextAotZiTraceAt, 5.0))
    {
        TraceAotZi();
    }
}

// An infected human back on RED in the wave by another way (they asked for
// RED, or RED had nobody left, teams_keep.inc) is a human again.
void ForgetAotZiReturned()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotZiInfected(client) && GetClientTeam(client) == view_as<int>(TFTeam_Red))
        {
            g_AotZiInfected[client] = 0;
            TF2_RemoveCondition(client, TFCond_RestrictToMelee);
            AotTrace("aot_zi_cure", "client=%d why=red_join team=%d", client, GetClientTeam(client));
        }
    }
}

void SayAotZiPlain()
{
    if (g_AotZiSaidPlain || !AreAotMapRulesWanted())
    {
        return;
    }
    g_AotZiSaidPlain = true;
    bool blu = IsAotLoadedBlu();
    LogMessage("AOT: Zombie Infection on %s plays as a plain map: %s", g_AotMap,
        blu ? "the humans play BLU and the robots RED" : "team mode keeps every human on RED, so the infected cannot join the robots (aot_mode defend or mixed plays it)");
    AotTrace("aot_zi_off", "reason=%s wave=%d", blu ? "humans_blu" : "team_mode", GetAotWave());
}

// For a test: the clock, both sides, and where the robots go.
void TraceAotZi()
{
    AotTrace("aot_zi", "wave=%d left=%d red=%d red_alive=%d infected=%d infected_alive=%d infections=%d robots=%d goal=%s",
        GetAotWave(), GetAotZiClockLeft(), CountAotHumans(view_as<int>(TFTeam_Red)), CountAotHumans(view_as<int>(TFTeam_Red), true),
        CountAotZiInfected(false), CountAotZiInfected(true), g_AotZiWaveInfections, CountAotZiRobots(),
        g_AotMarkerGoal[0] != '\0' ? g_AotMarkerGoal : "player");
}

// Map end: forget everything this mode kept.
void ResetAotZi()
{
    g_AotZiActive = false;
    g_AotZiCuring = false;
    g_AotZiSaidPlain = false;
    g_AotZiWaveInfections = 0;
    g_NextAotZiTraceAt = 0.0;
    for (int client = 0; client <= MaxClients; client++)
    {
        g_AotZiInfected[client] = 0;
    }
    ResetAotZiClock();
}
