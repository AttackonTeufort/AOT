// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_VSH_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_VSH_INCLUDED

// Versus Saxton Hale (#71): each wave ends with a giant robot Hale boss the
// humans must kill.
// The official mode is a VScript (vssaxtonhale/, and hell_of_a_mann/ on
// vsh_outburst) on top of an Arena map: one player is Hale, the rest fight
// him. AOT leaves the script out (entities.inc), so the map is the Arena map
// underneath it, played as Mann vs. Machine (goal_arena.inc's notes on the
// point and the respawn waves hold here too). What AOT does on it:
//   - RED's last area is the place on the map's mesh nearest RED's spawn
//     points, outside every spawn room (robots cannot walk into one). The
//     robots' marker goes there during a wave ("last"): every robot of the
//     wave walks at it;
//   - the wave's robots spawn as its mission makes them. Once the mission has
//     only its last quarter of them left to spawn (TF2's wave icons count the
//     robots alive and to come), the robot out on the map nearest RED's last
//     area becomes the boss: a giant robot (the stock giant model of its
//     class, a Heavy first), melee only, its health AOT_VSH_HEALTH times the
//     Tank's scale (tank_scale.inc: the humans it fights and the server's
//     weapon mod). The robots still alive, and the rest of the wave's robots
//     as they spawn, are its minions;
//   - its powers are stock attributes, conditions and pushes (goal_vsh_powers.inc):
//     a super jump at the nearest enemy, a weigh-down drop at the top of it,
//     a ground slam where it lands, and a rage that stuns the enemies near it
//     (TF2's ghost scare) and switches their sentries off for a while;
//   - the wave is lost the MvM way (AotAttackersReachedObjective) when the
//     boss reaches RED's last area ("hale") or every human defending is dead
//     at once while it lives ("wipe");
//   - killing it wins the wave: its minions fall with it, and any robot the
//     wave still spawns falls at its spawn, so the wave ends.
// With the humans attacking as BLU the robots defend, and no boss comes.
// Owned by the VS Saxton Hale helper. Called from mode_goals.inc only on this mode.
// Included from aot.sp, after outcome.inc and tank_scale.inc.

// The marker's kind (objective.inc keeps 7 characters), and the objectives
// for outcome.inc.
#define AOT_VSH_KIND "last"
#define AOT_VSH_REACHED "hale"
#define AOT_VSH_WIPED "wipe"
// The boss reaches RED's last area this close to it, across and up.
#define AOT_VSH_REACH 240.0
#define AOT_VSH_REACH_HEIGHT 160.0
// The wave's state.
#define AOT_VSH_MINIONS 0
#define AOT_VSH_DUE 1
#define AOT_VSH_BOSS 2
#define AOT_VSH_DOWN 3
#define AOT_VSH_LOST 4
// TF2's MVM_CLASS_FLAG_NORMAL: a wave icon of robots the wave waits for.
#define AOT_VSH_ICON_NORMAL 1
// Not in the first seconds of a wave, while its first robots appear.
#define AOT_VSH_DUE_AFTER 5.0
// The boss comes with this share of the wave's robots still to spawn (at
// least AOT_VSH_LAST_LEAST): they come as its minions.
#define AOT_VSH_LAST_SHARE 0.25
#define AOT_VSH_LAST_LEAST 3
// TF_DEATH_FEIGN_DEATH: a Dead Ringer's fake death.
#define AOT_VSH_FEIGN 32

// This map runs the VSH goal: TickAotVsh ran since the map started.
bool g_AotVshActive;
bool g_AotVshHooked;
int g_AotVshPhase;
float g_AotVshWaveAt;
float g_AotVshDueAt;
float g_NextAotVshTraceAt;
// The most robots the wave's icons counted: all of its robots, at its start.
int g_AotVshWaveMost;
// RED's last area (the defenders'), once found on this map.
bool g_AotVshHasLast;
float g_AotVshLast[3];
float g_NextAotVshLastAt;
// The boss: its userid, its health at the start, and whether it has its size.
int g_AotVshBoss;
int g_AotVshMax;
bool g_AotVshGrown;
// This wave's robots: spawned, spawned while the boss lived, felled after it.
int g_AotVshSpawned;
int g_AotVshMinions;
int g_AotVshFelled;

#include "goal_vsh_boss.inc"
#include "goal_vsh_powers.inc"

// ---- RED's last area ---------------------------------------------------------------

// The middle of the defenders' spawn points in use, moved out of their spawn
// room onto the mesh. False when the map has none yet (tried every 10 s).
bool FindAotVshLastArea(float area[3])
{
    if (!g_AotVshHasLast && AotDue(g_NextAotVshLastAt, 10.0))
    {
        g_AotVshHasLast = MeasureAotVshLastArea();
    }
    area = g_AotVshLast;
    return g_AotVshHasLast;
}

bool MeasureAotVshLastArea()
{
    TFTeam team = view_as<TFTeam>(GetAotDefendTeam());
    float sum[3];
    float origin[3];
    int count;
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (IsAotTeamSpawnInUse(entity, team))
        {
            GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
            AddVectors(sum, origin, sum);
            count++;
        }
    }
    if (count == 0)
    {
        return false;
    }
    ScaleVector(sum, 1.0 / float(count));
    float spawns[3];
    spawns = sum;
    MoveAotPointOutOfSpawn(sum);
    MoveAotPointOntoMesh(sum);
    if (IsAotInRespawnRoom(sum))
    {
        return false;
    }
    g_AotVshLast = sum;
    LogMessage("AOT: RED's last area on %s is at %.0f %.0f %.0f, %.0f units from the middle of its %d spawn points",
        g_AotMap, sum[0], sum[1], sum[2], GetVectorDistance(sum, spawns), count);
    AotTrace("aot_vsh_area", "x=%.0f y=%.0f z=%.0f spawns=%d from_spawns=%.0f", sum[0], sum[1], sum[2], count, GetVectorDistance(sum, spawns));
    return true;
}

// ---- Events ------------------------------------------------------------------------

void HookAotVshEvents()
{
    if (g_AotVshHooked)
    {
        return;
    }
    g_AotVshHooked = true;
    HookEvent("mvm_begin_wave", OnAotVshWaveBegin, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", OnAotVshWaveEnd, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", OnAotVshWaveEnd, EventHookMode_PostNoCopy);
    HookEvent("player_spawn", OnAotVshSpawn);
    HookEvent("player_death", OnAotVshDeath);
}

public void OnAotVshWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    if (!g_AotVshActive)
    {
        return;
    }
    ResetAotVshWave();
    g_AotVshWaveAt = GetGameTime();
    AotTrace("aot_vsh_wave", "wave=%d", GetAotWave());
}

public void OnAotVshWaveEnd(Event event, const char[] name, bool dontBroadcast)
{
    if (!g_AotVshActive)
    {
        return;
    }
    LogMessage("AOT: wave %d on %s ends (%s): %d robots spawned, %d while the boss lived, %d felled after it, boss %s",
        GetAotWave(), g_AotMap, name, g_AotVshSpawned, g_AotVshMinions, g_AotVshFelled, g_AotVshPhase == AOT_VSH_DOWN ? "killed"
        : (g_AotVshPhase == AOT_VSH_LOST ? "won" : (g_AotVshPhase == AOT_VSH_BOSS ? "alive" : "never came")));
    AotTrace("aot_vsh_end", "wave=%d event=%s phase=%d spawned=%d minions=%d felled=%d jumps=%d drops=%d slams=%d rages=%d", GetAotWave(),
        name, g_AotVshPhase, g_AotVshSpawned, g_AotVshMinions, g_AotVshFelled, g_AotVshJumps, g_AotVshDrops, g_AotVshSlams, g_AotVshRages);
    ResetAotVshWave();
}

// A robot spawns in a wave: one of the boss's minions while it lives; after
// it fell, the wave's last robots fall too.
public void OnAotVshSpawn(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (!g_AotVshActive || !IsAotWaveRunning() || !IsAotRobot(client))
    {
        return;
    }
    g_AotVshSpawned++;
    if (g_AotVshPhase == AOT_VSH_BOSS)
    {
        g_AotVshMinions++;
        AotTrace("aot_vsh_minion", "client=%d class=%d boss=%d minions=%d", client, view_as<int>(TF2_GetPlayerClass(client)),
            GetAotVshBoss(), g_AotVshMinions);
    }
    else if (g_AotVshPhase == AOT_VSH_DOWN)
    {
        CreateTimer(0.2, Timer_AotVshFell, GetClientUserId(client), TIMER_FLAG_NO_MAPCHANGE);
    }
}

public Action Timer_AotVshFell(Handle timer, int userid)
{
    int client = GetClientOfUserId(userid);
    if (g_AotVshPhase == AOT_VSH_DOWN && IsAotRobot(client))
    {
        FellAotVshRobot(client);
    }
    return Plugin_Stop;
}

void FellAotVshRobot(int client)
{
    g_AotVshFelled++;
    ForcePlayerSuicide(client);
}

public void OnAotVshDeath(Event event, const char[] name, bool dontBroadcast)
{
    // By its userid: TF2 may count it dead already.
    if (!g_AotVshActive || g_AotVshPhase != AOT_VSH_BOSS || g_AotVshBoss == 0 || event.GetInt("userid") != g_AotVshBoss
        || (event.GetInt("death_flags") & AOT_VSH_FEIGN))
    {
        return;
    }
    EndAotVshBoss(GetClientOfUserId(event.GetInt("attacker")), "killed");
}

// ---- The goal ----------------------------------------------------------------------

// Where the robots' marker goes on this mode and what it is. False hands the
// robots back to the usual goal (robot_goal.inc): between waves, with the
// humans attacking, and while RED's last area is not known.
bool FindAotVshGoal(float origin[3], char[] kind, int maxlen)
{
    if (!IsAotWaveRunning() || IsAotBluAttack() || !FindAotVshLastArea(origin))
    {
        return false;
    }
    strcopy(kind, maxlen, AOT_VSH_KIND);
    return true;
}

// ---- The tick ----------------------------------------------------------------------

// Every AOT tick (0.5 s) while this mode's map runs: the boss's coming, its
// state, and the wave lost to it.
void TickAotVsh()
{
    if (!g_AotVshActive)
    {
        g_AotVshActive = true;
        PrecacheAotVshBoss();
    }
    if (!g_AotRuntime || !IsAotMvmGame())
    {
        return;
    }
    HookAotVshEvents();
    if (!IsAotWaveRunning() || IsAotBluAttack())
    {
        return;
    }
    int left;
    int toSpawn = CountAotVshToSpawn(left);
    if (left > g_AotVshWaveMost)
    {
        g_AotVshWaveMost = left;
    }
    switch (g_AotVshPhase)
    {
        case AOT_VSH_MINIONS:
        {
            int last = RoundToCeil(float(g_AotVshWaveMost) * AOT_VSH_LAST_SHARE);
            if (last < AOT_VSH_LAST_LEAST)
            {
                last = AOT_VSH_LAST_LEAST;
            }
            if (left > 0 && toSpawn <= last && GetGameTime() - g_AotVshWaveAt >= AOT_VSH_DUE_AFTER)
            {
                g_AotVshPhase = AOT_VSH_DUE;
                g_AotVshDueAt = GetGameTime();
                LogMessage("AOT: wave %d on %s has %d of its %d robots left to spawn (%d alive); the boss comes", GetAotWave(), g_AotMap,
                    toSpawn, g_AotVshWaveMost, left - toSpawn);
                AotTrace("aot_vsh_due", "wave=%d left=%d to_spawn=%d most=%d spawned=%d", GetAotWave(), left, toSpawn, g_AotVshWaveMost,
                    g_AotVshSpawned);
            }
        }
        case AOT_VSH_DUE:
        {
            TryAotVshBoss();
        }
        case AOT_VSH_BOSS:
        {
            TickAotVshBoss();
        }
    }
    if (AotDue(g_NextAotVshTraceAt, 5.0))
    {
        TraceAotVsh(left, toSpawn);
    }
}

// The boss's upkeep: its size, and whether it won the wave.
void TickAotVshBoss()
{
    int boss = GetAotVshBoss();
    if (boss == -1)
    {
        EndAotVshBoss(-1, "gone");
        return;
    }
    KeepAotVshBossSize(boss);
    float origin[3];
    float area[3];
    GetClientAbsOrigin(boss, origin);
    if (FindAotVshLastArea(area) && GetAotVshFlatDistance(origin, area) <= AOT_VSH_REACH && FloatAbs(origin[2] - area[2]) <= AOT_VSH_REACH_HEIGHT)
    {
        LoseAotVshWave(boss, AOT_VSH_REACHED, "reached RED's last area");
        return;
    }
    int team = GetAotDefendTeam();
    if (CountAotHumans(team) > 0 && CountAotHumans(team, true) == 0)
    {
        LoseAotVshWave(boss, AOT_VSH_WIPED, "wiped out RED");
    }
}

float GetAotVshFlatDistance(const float a[3], const float b[3])
{
    float dx = a[0] - b[0];
    float dy = a[1] - b[1];
    return SquareRoot(dx * dx + dy * dy);
}

void LoseAotVshWave(int boss, const char[] objective, const char[] how)
{
    g_AotVshPhase = AOT_VSH_LOST;
    StopAotVshPowers(boss);
    LogMessage("AOT: the boss %N %s on %s in wave %d with %d of %d health; RED loses the wave", boss, how, g_AotMap, GetAotWave(),
        GetClientHealth(boss), g_AotVshMax);
    AotTrace("aot_vsh_lost", "wave=%d by=%s client=%d health=%d max=%d", GetAotWave(), objective, boss, GetClientHealth(boss), g_AotVshMax);
    AotAttackersReachedObjective(boss, -1, objective);
}

// For a test, every 5 s of a wave (the lane keeps every sixth "aot_vsh wave" line).
void TraceAotVsh(int left, int toSpawn)
{
    int boss = GetAotVshBoss();
    float origin[3];
    float area[3];
    float distance = -1.0;
    if (boss != -1 && FindAotVshLastArea(area))
    {
        GetClientAbsOrigin(boss, origin);
        distance = GetVectorDistance(origin, area);
    }
    int team = GetAotDefendTeam();
    AotTrace("aot_vsh", "wave=%d t=%.0f phase=%d left=%d to_spawn=%d spawned=%d minions=%d boss=%d health=%d max=%d to_area=%.0f rage=%.0f humans=%d alive=%d goal=%s",
        GetAotWave(), GetGameTime() - g_AotVshWaveAt, g_AotVshPhase, left, toSpawn, g_AotVshSpawned, g_AotVshMinions, boss,
        boss != -1 ? GetClientHealth(boss) : 0, g_AotVshMax, distance, g_AotVshRage, CountAotHumans(team), CountAotHumans(team, true),
        g_AotMarkerGoal[0] != '\0' ? g_AotMarkerGoal : "player");
}

// The wave's state back to its start: a new wave, or one that ended.
void ResetAotVshWave()
{
    StopAotVshPowers(GetAotVshBoss());
    g_AotVshPhase = AOT_VSH_MINIONS;
    g_AotVshBoss = 0;
    g_AotVshMax = 0;
    g_AotVshGrown = false;
    g_AotVshDueAt = 0.0;
    g_AotVshWaveMost = 0;
    g_AotVshSpawned = 0;
    g_AotVshMinions = 0;
    g_AotVshFelled = 0;
    g_AotVshRage = 0.0;
    g_AotVshJumps = 0;
    g_AotVshDrops = 0;
    g_AotVshSlams = 0;
    g_AotVshRages = 0;
}

// Map end: forget everything this mode kept.
void ResetAotVsh()
{
    ResetAotVshWave();
    g_AotVshActive = false;
    g_AotVshHasLast = false;
    g_AotVshWaveAt = 0.0;
    g_NextAotVshTraceAt = 0.0;
    g_NextAotVshLastAt = 0.0;
}
