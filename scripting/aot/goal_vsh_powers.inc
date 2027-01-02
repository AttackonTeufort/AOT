// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_VSH_POWERS_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_VSH_POWERS_INCLUDED

// The Versus Saxton Hale boss's powers (goal_vsh.inc), Hale's own made from
// stock parts: pushes (a velocity, as any blast gives), gravity, damage, and
// TF2's stun condition. Nothing new is sent to a client.
//   - super jump: every AOT_VSH_JUMP_EVERY seconds on the ground it leaps at
//     the nearest enemy it can reach, or else on towards RED's last area;
//   - weigh-down: at the top of the leap it drops hard (high gravity and a
//     push down);
//   - ground slam: where it lands from the drop, enemies near it it can see
//     take damage and are thrown off, buildings take double;
//   - rage: its meter fills with the damage it takes and with time; full,
//     with an enemy close by, it stuns every enemy near it it can see with
//     TF2's ghost scare and switches off their sentries for a while.
// A 0.1 s timer runs them while the boss lives (only one file may have
// OnPlayerRunCmd: goal_pass_throw.inc).
// Included from goal_vsh.inc.

#define AOT_VSH_POWER_TICK 0.1
// Super jump.
#define AOT_VSH_JUMP_FIRST 6.0
#define AOT_VSH_JUMP_EVERY 12.0
#define AOT_VSH_JUMP_RANGE 1500.0
#define AOT_VSH_JUMP_AREA 600.0
#define AOT_VSH_JUMP_UP 950.0
#define AOT_VSH_JUMP_ACROSS 900.0
// Its push across covers the way in about this long in the air.
#define AOT_VSH_JUMP_AIRTIME 1.6
// Weigh-down: still in the air this long into the leap, once it no longer
// climbs fast: the top of the leap, or a ceiling it hit (on vsh_skirmish
// every leap under one landed before the top, so it never dropped).
#define AOT_VSH_DROP_AFTER 0.3
#define AOT_VSH_DROP_CLIMB 200.0
#define AOT_VSH_DROP_GRAVITY 3.0
#define AOT_VSH_DROP_SPEED 1100.0
// A leap that never lands (a ledge, a pit) is over after this.
#define AOT_VSH_AIR_MOST 6.0
// Ground slam.
#define AOT_VSH_SLAM_RADIUS 450.0
#define AOT_VSH_SLAM_DAMAGE 80.0
#define AOT_VSH_SLAM_EDGE 0.4
#define AOT_VSH_SLAM_OUT 500.0
#define AOT_VSH_SLAM_UP 350.0
// Rage: full at 100; a share of its health taken fills it, and so does time.
#define AOT_VSH_RAGE_FULL 100.0
#define AOT_VSH_RAGE_SHARE 0.15
#define AOT_VSH_RAGE_SECONDS 30.0
#define AOT_VSH_RAGE_RADIUS 650.0
#define AOT_VSH_RAGE_STUN 5.0
#define AOT_VSH_RAGE_SENTRY 6.0
// TF2's eye height on a robot at giant size, about; and a player's middle.
#define AOT_VSH_EYE 100.0
#define AOT_VSH_MIDDLE 40.0

float g_AotVshRage;
// Bumped to stop the running power timer (a timer handle would be gone at a
// map change already).
int g_AotVshPowerSerial;
float g_NextAotVshJumpAt;
bool g_AotVshAir;
bool g_AotVshDropped;
float g_AotVshJumpedAt;
int g_AotVshJumps;
int g_AotVshDrops;
int g_AotVshSlams;
int g_AotVshRages;

void StartAotVshPowers(int boss)
{
    g_AotVshPowerSerial++;
    g_AotVshRage = 0.0;
    g_AotVshAir = false;
    g_AotVshDropped = false;
    g_NextAotVshJumpAt = GetGameTime() + AOT_VSH_JUMP_FIRST;
    SDKHook(boss, SDKHook_OnTakeDamagePost, OnAotVshBossHurt);
    CreateTimer(AOT_VSH_POWER_TICK, Timer_AotVshPowers, g_AotVshPowerSerial, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

// Any time the boss's reign ends; boss may be -1 (dead, gone).
void StopAotVshPowers(int boss)
{
    g_AotVshPowerSerial++;
    g_AotVshAir = false;
    if (boss > 0 && boss <= MaxClients && IsClientInGame(boss))
    {
        SetEntityGravity(boss, 1.0);
        SDKUnhook(boss, SDKHook_OnTakeDamagePost, OnAotVshBossHurt);
    }
}

public void OnAotVshBossHurt(int victim, int attacker, int inflictor, float damage, int damagetype)
{
    if (victim != GetAotVshBoss() || g_AotVshMax <= 0 || attacker < 1 || attacker > MaxClients || attacker == victim)
    {
        return;
    }
    AddAotVshRage(damage / (float(g_AotVshMax) * AOT_VSH_RAGE_SHARE) * AOT_VSH_RAGE_FULL);
}

void AddAotVshRage(float amount)
{
    g_AotVshRage += amount;
    if (g_AotVshRage > AOT_VSH_RAGE_FULL)
    {
        g_AotVshRage = AOT_VSH_RAGE_FULL;
    }
}

public Action Timer_AotVshPowers(Handle timer, int serial)
{
    int boss = GetAotVshBoss();
    if (serial != g_AotVshPowerSerial || boss == -1 || g_AotVshPhase != AOT_VSH_BOSS)
    {
        return Plugin_Stop;
    }
    AddAotVshRage(AOT_VSH_RAGE_FULL / AOT_VSH_RAGE_SECONDS * AOT_VSH_POWER_TICK);
    if (g_AotVshRage >= AOT_VSH_RAGE_FULL)
    {
        TryAotVshRage(boss);
    }
    bool ground = (GetEntityFlags(boss) & FL_ONGROUND) != 0;
    float now = GetGameTime();
    if (g_AotVshAir)
    {
        float since = now - g_AotVshJumpedAt;
        float velocity[3];
        GetEntPropVector(boss, Prop_Data, "m_vecAbsVelocity", velocity);
        if (!g_AotVshDropped && !ground && since >= AOT_VSH_DROP_AFTER && velocity[2] < AOT_VSH_DROP_CLIMB)
        {
            WeighAotVshDown(boss, velocity);
        }
        else if ((ground && since >= 0.3) || since >= AOT_VSH_AIR_MOST)
        {
            LandAotVsh(boss, ground);
        }
    }
    else if (ground && now >= g_NextAotVshJumpAt)
    {
        TryAotVshJump(boss);
    }
    return Plugin_Continue;
}

// ---- Super jump --------------------------------------------------------------------

// The nearest living enemy within reach, or RED's last area when it is far;
// no leap when neither (it is at the door already, and walks).
void TryAotVshJump(int boss)
{
    g_NextAotVshJumpAt = GetGameTime() + AOT_VSH_JUMP_EVERY;
    float origin[3];
    float target[3];
    GetClientAbsOrigin(boss, origin);
    int enemy = FindAotVshNearestEnemy(boss, origin, AOT_VSH_JUMP_RANGE, false);
    char at[8] = "enemy";
    if (enemy != -1)
    {
        GetClientAbsOrigin(enemy, target);
    }
    else if (!FindAotVshLastArea(target) || GetVectorDistance(origin, target) <= AOT_VSH_JUMP_AREA)
    {
        return;
    }
    else
    {
        strcopy(at, sizeof(at), "area");
    }
    float velocity[3];
    velocity[0] = target[0] - origin[0];
    velocity[1] = target[1] - origin[1];
    float across = SquareRoot(velocity[0] * velocity[0] + velocity[1] * velocity[1]);
    float speed = across / AOT_VSH_JUMP_AIRTIME;
    if (speed > AOT_VSH_JUMP_ACROSS)
    {
        speed = AOT_VSH_JUMP_ACROSS;
    }
    if (across > 0.0)
    {
        ScaleVector(velocity, speed / across);
    }
    velocity[2] = AOT_VSH_JUMP_UP;
    TeleportEntity(boss, NULL_VECTOR, NULL_VECTOR, velocity);
    g_AotVshAir = true;
    g_AotVshDropped = false;
    g_AotVshJumpedAt = GetGameTime();
    g_AotVshJumps++;
    AotTrace("aot_vsh_power", "power=jump client=%d at=%s target=%d distance=%.0f speed=%.0f up=%.0f count=%d", boss, at,
        enemy, GetVectorDistance(origin, target), speed, AOT_VSH_JUMP_UP, g_AotVshJumps);
}

// ---- Weigh-down and slam -----------------------------------------------------------

void WeighAotVshDown(int boss, float velocity[3])
{
    g_AotVshDropped = true;
    g_AotVshDrops++;
    SetEntityGravity(boss, AOT_VSH_DROP_GRAVITY);
    velocity[0] *= 0.5;
    velocity[1] *= 0.5;
    velocity[2] = -AOT_VSH_DROP_SPEED;
    TeleportEntity(boss, NULL_VECTOR, NULL_VECTOR, velocity);
    float origin[3];
    GetClientAbsOrigin(boss, origin);
    AotTrace("aot_vsh_power", "power=weighdown client=%d gravity=%.1f speed=%.0f z=%.0f count=%d", boss, AOT_VSH_DROP_GRAVITY,
        AOT_VSH_DROP_SPEED, origin[2], g_AotVshDrops);
}

void LandAotVsh(int boss, bool ground)
{
    g_AotVshAir = false;
    SetEntityGravity(boss, 1.0);
    if (g_AotVshDropped && ground)
    {
        SlamAotVsh(boss);
    }
}

// Enemies within the radius it can see take damage that falls off to the
// edge and are thrown off; their buildings take twice as much.
void SlamAotVsh(int boss)
{
    g_AotVshSlams++;
    float origin[3];
    GetClientAbsOrigin(boss, origin);
    int team = GetAotTargetTeam();
    int hits;
    float spot[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || !IsPlayerAlive(client) || GetClientTeam(client) != team)
        {
            continue;
        }
        GetClientAbsOrigin(client, spot);
        float distance = GetVectorDistance(origin, spot);
        if (distance > AOT_VSH_SLAM_RADIUS || !CanAotVshSee(boss, origin, spot))
        {
            continue;
        }
        SDKHooks_TakeDamage(client, boss, boss, GetAotVshSlamDamage(distance), DMG_CLUB);
        float push[3];
        SubtractVectors(spot, origin, push);
        push[2] = 0.0;
        NormalizeVector(push, push);
        ScaleVector(push, AOT_VSH_SLAM_OUT);
        push[2] = AOT_VSH_SLAM_UP;
        float velocity[3];
        GetEntPropVector(client, Prop_Data, "m_vecAbsVelocity", velocity);
        AddVectors(velocity, push, velocity);
        TeleportEntity(client, NULL_VECTOR, NULL_VECTOR, velocity);
        hits++;
    }
    int buildings;
    char classname[32];
    int max = GetMaxEntities();
    for (int entity = MaxClients + 1; entity < max; entity++)
    {
        if (!IsValidEdict(entity) || !GetEdictClassname(entity, classname, sizeof(classname)) || strncmp(classname, "obj_", 4) != 0
            || GetEntProp(entity, Prop_Send, "m_iTeamNum") != team)
        {
            continue;
        }
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", spot);
        float distance = GetVectorDistance(origin, spot);
        if (distance <= AOT_VSH_SLAM_RADIUS && CanAotVshSee(boss, origin, spot))
        {
            SDKHooks_TakeDamage(entity, boss, boss, 2.0 * GetAotVshSlamDamage(distance), DMG_BLAST);
            buildings++;
        }
    }
    AotTrace("aot_vsh_power", "power=slam client=%d radius=%.0f hits=%d buildings=%d damage=%.0f count=%d", boss, AOT_VSH_SLAM_RADIUS,
        hits, buildings, AOT_VSH_SLAM_DAMAGE * g_AotVshDamageScale, g_AotVshSlams);
}

float GetAotVshSlamDamage(float distance)
{
    float share = 1.0 - (1.0 - AOT_VSH_SLAM_EDGE) * distance / AOT_VSH_SLAM_RADIUS;
    return AOT_VSH_SLAM_DAMAGE * share * g_AotVshDamageScale;
}

// ---- Rage --------------------------------------------------------------------------

// Full rage fires once an enemy is close enough to be hit by it.
void TryAotVshRage(int boss)
{
    float origin[3];
    GetClientAbsOrigin(boss, origin);
    if (FindAotVshNearestEnemy(boss, origin, AOT_VSH_RAGE_RADIUS, true) == -1)
    {
        return;
    }
    g_AotVshRage = 0.0;
    g_AotVshRages++;
    int team = GetAotTargetTeam();
    int stunned;
    float spot[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || !IsPlayerAlive(client) || GetClientTeam(client) != team)
        {
            continue;
        }
        GetClientAbsOrigin(client, spot);
        if (GetVectorDistance(origin, spot) <= AOT_VSH_RAGE_RADIUS && CanAotVshSee(boss, origin, spot))
        {
            TF2_StunPlayer(client, AOT_VSH_RAGE_STUN, 0.0, TF_STUNFLAGS_GHOSTSCARE, boss);
            stunned++;
        }
    }
    int sentries;
    int sentry = -1;
    while ((sentry = FindEntityByClassname(sentry, "obj_sentrygun")) != -1)
    {
        GetEntPropVector(sentry, Prop_Data, "m_vecAbsOrigin", spot);
        if (GetEntProp(sentry, Prop_Send, "m_iTeamNum") == team && GetVectorDistance(origin, spot) <= AOT_VSH_RAGE_RADIUS
            && !GetEntProp(sentry, Prop_Send, "m_bDisabled"))
        {
            AcceptEntityInput(sentry, "Disable");
            CreateTimer(AOT_VSH_RAGE_SENTRY, Timer_AotVshSentryBack, EntIndexToEntRef(sentry), TIMER_FLAG_NO_MAPCHANGE);
            sentries++;
        }
    }
    EmitGameSoundToAll("MVM.GiantHeavyEntrance", boss);
    AotTrace("aot_vsh_power", "power=rage client=%d radius=%.0f stunned=%d sentries=%d stun=%.0f count=%d", boss, AOT_VSH_RAGE_RADIUS,
        stunned, sentries, AOT_VSH_RAGE_STUN, g_AotVshRages);
}

// A sentry the rage switched off comes back on, unless a sapper is on it now.
public Action Timer_AotVshSentryBack(Handle timer, int ref)
{
    int sentry = EntRefToEntIndex(ref);
    if (sentry != INVALID_ENT_REFERENCE && !GetEntProp(sentry, Prop_Send, "m_bHasSapper"))
    {
        AcceptEntityInput(sentry, "Enable");
    }
    return Plugin_Stop;
}

// ---- Shared ------------------------------------------------------------------------

// The nearest living enemy within range (one it can see when see is set), or -1.
int FindAotVshNearestEnemy(int boss, const float origin[3], float range, bool see)
{
    int team = GetAotTargetTeam();
    int best = -1;
    float bestDistance = range;
    float spot[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || !IsPlayerAlive(client) || GetClientTeam(client) != team)
        {
            continue;
        }
        GetClientAbsOrigin(client, spot);
        float distance = GetVectorDistance(origin, spot);
        if (distance <= bestDistance && (!see || CanAotVshSee(boss, origin, spot)))
        {
            best = client;
            bestDistance = distance;
        }
    }
    return best;
}

// Nothing of the world (brushes) between the boss's eyes and a spot's middle.
bool CanAotVshSee(int boss, const float origin[3], const float spot[3])
{
    float from[3];
    float to[3];
    from = origin;
    from[2] += AOT_VSH_EYE;
    to = spot;
    to[2] += AOT_VSH_MIDDLE;
    TR_TraceRayFilter(from, to, MASK_SOLID_BRUSHONLY, RayType_EndPoint, AotFitTraceFilter, boss);
    return !TR_DidHit();
}
