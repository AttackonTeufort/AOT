// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_WON_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_WON_INCLUDED

// The AOT host check: a won wave restarts nothing, on every map and for both
// sides (aot/wave_finish.inc, aot/putback.inc).
//  1. Hold (the humans on RED, King of the Hill and Zombie Infection): RED
//     keeps the hill, or lives, until its clock has run out and wins the wave.
//     Every other wave of RED's is won by killing the robots, and BLU's by its
//     objective (attack.inc).
//  2. As wave 1 is won a building is put on the map. From then until wave 2
//     begins every round start is counted, and for WON_SPAWNS seconds every
//     spawn of the stand-in, if it was alive.
//  3. When wave 2 begins the building must still be there, and the doors, the
//     spawn rooms and the points must be as when wave 1 began (putback.inc).
//  4. Wave 2: attacking, the stand-in completes the objective once more and
//     wins, when the mission has a third wave. Defending, the robots take a
//     point or the intel again if they did in wave 1; else one must walk
//     WON_WALK units, take the intel or move a cart WON_CART of its way.
// One line a map:
//   [HOSTCHECK] WON map=<map> by=<objective|robots> did=<...> finish=<done|
//               restart|next_stage|robots> how=<put_back|restart|skipped|none>
//               stage=<0|1: the next wave is on another stage> alive=<0|1>
//               rounds=<...> respawns=<...> building=<0|1> doors=<not as
//               before> rooms=<...> points=<...> wave2=<0|1> again=<1|0|-1 not
//               tried> walked=<units>
// Included from payload.inc.

#include "freed.inc"
#include "locked.inc"

#define WON_SPAWNS 7.0
// The robot that carries cp_carrier's flag walks at half speed: with wave 1's
// Scouts the first point falls after up to 180 seconds, and wave 2 has Demomen
// and giants.
#define WON_OBJECTIVE 420
// While that lasts, where the flags are goes to the log this often.
#define WON_FLAGS 60
#define WON_ATTACK 270
#define WON_WALK_TIME 90
#define WON_WALK 400.0
#define WON_CART 0.03

float g_WonAt;
bool g_WonAlive;
int g_WonRounds;
int g_WonRespawns;
int g_WonBuilding;
bool g_WonBuilt;
bool g_WonObjective;
bool g_WonStage;
char g_WonFinish[16];
char g_WonHow[16];
int g_WonDiffs[3];
// 0 before wave 2, 1 in it, 2 its objective is done.
int g_WonStep;
int g_WonTicks;
int g_WonAgain;
int g_WonCaptured;
float g_WonWalked;
// The robots took the intel or moved a cart; each cart's place before (-1).
bool g_WonPlayed;
float g_WonCart[4];
float g_WonFrom[MAXPLAYERS + 1][3];
bool g_WonSeen[MAXPLAYERS + 1];
bool g_WonHooked;
bool g_HoldLocked;

void ResetWon()
{
    if (!g_WonHooked)
    {
        g_WonHooked = true;
        HookEvent("teamplay_round_start", Event_WonRound, EventHookMode_PostNoCopy);
        HookEvent("player_spawn", Event_WonSpawn);
    }
    g_WonAt = 0.0;
    g_WonAlive = false;
    g_WonRounds = 0;
    g_WonRespawns = 0;
    g_WonBuilding = INVALID_ENT_REFERENCE;
    g_WonBuilt = false;
    g_WonObjective = false;
    g_WonStage = false;
    strcopy(g_WonFinish, sizeof(g_WonFinish), "robots");
    strcopy(g_WonHow, sizeof(g_WonHow), "none");
    g_WonStep = 0;
    g_WonTicks = 0;
    g_WonAgain = -1;
    g_WonCaptured = 0;
    g_WonWalked = 0.0;
    g_WonPlayed = false;
    g_HoldLocked = false;
    ResetFreed();
    ResetLocked();
    for (int kind = 0; kind < 3; kind++)
    {
        g_WonDiffs[kind] = 0;
    }
    for (int client = 0; client <= MaxClients; client++)
    {
        g_WonSeen[client] = false;
    }
}

public void Event_WonRound(Event event, const char[] name, bool dontBroadcast)
{
    if (g_WaveWon && g_WonStep == 0)
    {
        g_WonRounds++;
    }
}

public void Event_WonSpawn(Event event, const char[] name, bool dontBroadcast)
{
    if (g_WaveWon && g_WonStep == 0 && g_WonAlive && GetGameTime() - g_WonAt < WON_SPAWNS && GetClientOfUserId(event.GetInt("userid")) == StandIn())
    {
        g_WonRespawns++;
    }
}

void WonSawTrace(const char[] kind, const char[] detail)
{
    FreedSawTrace(kind, detail);
    if (g_WonStep != 0)
    {
        return;
    }
    int at = StrContains(detail, "result=");
    if (at == -1)
    {
        return;
    }
    if (StrEqual(kind, "aot_wave_finish"))
    {
        strcopy(g_WonFinish, sizeof(g_WonFinish), detail[at + 7]);
        g_WonStage = g_WonStage || StrEqual(g_WonFinish, "next_stage");
    }
    else if (StrEqual(kind, "aot_cart_reset"))
    {
        g_WonStage = g_WonStage || StrContains(detail, "reason=next_stage") != -1;
    }
}

// Wave 1 is won: the event comes from TF2, or from AOT before its restart.
void WonFirst(int standIn)
{
    g_WonAt = GetGameTime();
    g_WonAlive = standIn > 0 && IsPlayerAlive(standIn);
    g_WonObjective = g_AttackWon;
    if (g_HoldLocked)
    {
        SetHillCapture(RobotSide(), true);
    }
    float at[3];
    if (standIn > 0)
    {
        GetClientAbsOrigin(standIn, at);
    }
    int building = CreateEntityByName("obj_dispenser");
    if (building == -1)
    {
        return;
    }
    DispatchKeyValueInt(building, "TeamNum", HumanSide());
    DispatchKeyValueVector(building, "origin", at);
    DispatchSpawn(building);
    SetEntProp(building, Prop_Data, "m_takedamage", 0);
    // The stand-in walks through it: FSOLID_NOT_SOLID.
    SetEntProp(building, Prop_Data, "m_usSolidFlags", GetEntProp(building, Prop_Data, "m_usSolidFlags") | 4);
    g_WonBuilding = EntIndexToEntRef(building);
}

// Wave 2 is won too.
void WonAgain()
{
    if (g_WonStep == 1)
    {
        g_WonAgain = 1;
    }
}

int WonWaveCount()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    return resource != -1 ? GetEntProp(resource, Prop_Send, "m_nMannVsMachineMaxWaveCount") : 0;
}

// Wave 2 begins (and wave 3, once wave 2 was won).
void WonSawNextWave()
{
    if (g_WonStep != 0)
    {
        return;
    }
    // On a map with a cart PutbackSawWave2 has just compared.
    if (g_PutbackStep == 0)
    {
        NotePutback(true);
    }
    for (int kind = 0; kind < 3; kind++)
    {
        g_WonDiffs[kind] = g_PutbackDiffs[kind];
    }
    strcopy(g_WonHow, sizeof(g_WonHow), g_PutbackHow);
    int building = EntRefToEntIndex(g_WonBuilding);
    g_WonBuilt = building != INVALID_ENT_REFERENCE;
    if (g_WonBuilt)
    {
        RemoveEntity(building);
    }
    g_WonStep = 1;
    g_WonTicks = 0;
    g_WonCaptured = g_Captured;
    if (g_PutbackStep == 0)
    {
        g_Captured = 0;
    }
}

// Each second once wave 1 was won; true while wave 2's objective is played.
bool WonTick(int standIn)
{
    if (g_WonStep != 1)
    {
        return false;
    }
    g_WonTicks++;
    if (IsAttackMode())
    {
        return WonAttackTick(standIn);
    }
    WonWalkTick();
    WonPlayedTick();
    bool running = GameRules_GetRoundState() == RoundState_RoundRunning;
    if (g_PutbackStep == 0 && g_WonCaptured > 0)
    {
        if (g_Captured == 0 && running && g_WonTicks < WON_OBJECTIVE)
        {
            if (g_WonTicks % WON_FLAGS == 0)
            {
                PrintFlags(standIn);
            }
            return true;
        }
        // Slow robots can still be carrying the intel home as the time runs out.
        g_WonAgain = g_Captured > 0 || (g_WonPlayed && StrEqual(g_PlayKind, "ctf")) ? 1 : 0;
    }
    else
    {
        if (g_WonWalked < WON_WALK && !g_WonPlayed && running && g_WonTicks < WON_WALK_TIME)
        {
            return true;
        }
        g_WonAgain = g_WonWalked >= WON_WALK || g_WonPlayed ? 1 : 0;
    }
    if (g_PutbackStep == 0)
    {
        g_Captured = g_WonCaptured;
    }
    g_WonStep = 2;
    return false;
}

bool WonAttackTick(int standIn)
{
    if (WonWaveCount() < 3 || g_WonStage)
    {
        // Winning wave 2 would end the mission.
        g_WonStep = 2;
        return false;
    }
    if (g_WonAgain != 1 && g_WonTicks < WON_ATTACK)
    {
        AttackOrKill(standIn, g_WonTicks);
        return true;
    }
    g_WonStep = 2;
    if (g_WonAgain != 1)
    {
        g_WonAgain = 0;
        return false;
    }
    // Between waves again: the restart (restart.inc) is wave 3's.
    g_Wave2 = 0;
    g_PlayTicks = PLAY_CLOSETS_AFTER;
    return true;
}

// The intel is not at home, or a cart is WON_CART of its track further.
void WonPlayedTick()
{
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        g_WonPlayed = g_WonPlayed || GetEntProp(flag, Prop_Send, "m_nFlagStatus") != 0;
    }
    int watcher = -1;
    for (int slot = 0; slot < sizeof(g_WonCart) && (watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1; slot++)
    {
        float progress = GetEntPropFloat(watcher, Prop_Send, "m_flTotalProgress");
        if (g_WonTicks == 1)
        {
            g_WonCart[slot] = progress;
        }
        g_WonPlayed = g_WonPlayed || progress - g_WonCart[slot] >= WON_CART;
    }
}

// The farthest a robot is from where it was first seen in wave 2.
void WonWalkTick()
{
    float at[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || !IsPlayerAlive(client) || !AOT_IsMissionBot(client))
        {
            g_WonSeen[client] = false;
            continue;
        }
        GetClientAbsOrigin(client, at);
        if (!g_WonSeen[client])
        {
            g_WonSeen[client] = true;
            g_WonFrom[client] = at;
            continue;
        }
        float walked = GetVectorDistance(at, g_WonFrom[client]);
        g_WonWalked = walked > g_WonWalked ? walked : g_WonWalked;
    }
}

// ---- RED holds out -------------------------------------------------------------------

// Each second of step 2 of the play; true while RED wins by its clock.
bool HoldTick(int standIn, int ticks)
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    bool hill = GameRules_GetProp("m_bPlayingKoth") != 0;
    if (standIn <= 0 || IsAttackMode() || ticks > HOLD_TIME || (!hill && strncmp(map, "zi_", 3) != 0) || GameRules_GetRoundState() != RoundState_RoundRunning)
    {
        return false;
    }
    if (!hill)
    {
        return true;
    }
    if (!g_HoldLocked)
    {
        g_HoldLocked = true;
        SetHillCapture(RobotSide(), false);
    }
    // Every hill: RED's clock runs only while it holds them all (2koth_abbey).
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        if (GetEntProp(point, Prop_Send, "m_iTeamNum") != HumanSide())
        {
            SetVariantInt(HumanSide());
            AcceptEntityInput(point, "SetOwner", standIn, standIn);
        }
    }
    return true;
}

void SetHillCapture(int team, bool allowed)
{
    char input[8];
    FormatEx(input, sizeof(input), "%d %d", team, allowed);
    int area = -1;
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
    {
        SetVariantString(input);
        AcceptEntityInput(area, "SetTeamCanCap");
    }
}

void PrintWon(const char[] map)
{
    PrintFreed(map);
    PrintLocked(map);
    if (!g_WaveWon || g_Wave2 == -1)
    {
        return;
    }
    PrintToServer("[HOSTCHECK] WON map=%s by=%s did=%s finish=%s how=%s stage=%d alive=%d rounds=%d respawns=%d building=%d doors=%d rooms=%d points=%d wave2=%d again=%d walked=%.0f",
        map, g_WonObjective ? "objective" : "robots", g_AttackDid, g_WonFinish, g_WonHow, g_WonStage, g_WonAlive, g_WonRounds, g_WonRespawns, g_WonBuilt,
        g_WonDiffs[0], g_WonDiffs[1], g_WonDiffs[2], g_WonStep > 0, g_WonAgain, g_WonWalked);
}
