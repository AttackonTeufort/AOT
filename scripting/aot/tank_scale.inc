// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_SCALE_INCLUDED
    #endinput
#endif
#define _AOT_TANK_SCALE_INCLUDED

// AOT Tank: health and damage for the humans fighting it and the server
// (github.com/AttackonTeufort/AOT/issues/14). The formula is
// tank_scale_math.inc. The health a Tank has after tank_start.inc (its
// mission's, by the track ahead) is its base. Its most health is the base
// times the scale, and is worked out again each second (TickAotTank), so a
// human who joins, leaves or changes team, or a change of aot_tank_scale or
// aot_tank_server_scale, changes it mid-wave; the Tank keeps the share of
// health it had. Its hits on players and buildings (blu_rules.inc) are scaled
// the same way. BLU's Tank, when the humans attack as BLU, fights the robots:
// aot_blu_tank_health sets it, this does not.
// Included from aot.sp, after tank_start.inc.

#include "tank_scale_math.inc"

// g_AotTanks columns (tank.inc): the base health, and the scale it has now.
#define AOT_TANK_COL_BASE 6
#define AOT_TANK_COL_SCALE 7

ConVar g_CvarAotTankScale;
ConVar g_CvarAotTankServerScale;

void InitAotTankScale()
{
    g_CvarAotTankScale = CreateConVar("aot_tank_scale", "1", "Scale each Tank's health and damage to the humans fighting it and the server's weapon mod (0: mission health)", _, true, 0.0, true, 1.0);
    g_CvarAotTankServerScale = CreateConVar("aot_tank_server_scale", "0", "Tank health and damage multiplier for the server: 0 reads the weapon mod (tf2x1000: 11, tf2x10: 1.1, none: 1), above 0 is used as it is", _, true, 0.0, true, 1000.0);
}

static bool IsAotTankModOn(const char[] name)
{
    ConVar cvar = FindConVar(name);
    return cvar != null && cvar.IntValue == 1;
}

float GetAotTankServerScale()
{
    return GetAotTankServerScaleFor(IsAotTankModOn("tf2x10_enabled"), IsAotTankModOn("tf2x1000_enabled"), g_CvarAotTankServerScale.FloatValue);
}

bool IsAotTankScaled()
{
    return g_CvarAotTankScale.BoolValue && !IsAotBluAttack();
}

// The humans on the team the Tank is not on.
int CountAotTankFoes(int tank)
{
    int team = GetEntProp(tank, Prop_Send, "m_iTeamNum");
    return CountAotHumans(team == view_as<int>(TFTeam_Red) ? view_as<int>(TFTeam_Blue) : view_as<int>(TFTeam_Red));
}

// Right after ScaleAotTankHealth: that health is the base from now on.
void StartAotTankScale(int tank, int row)
{
    g_AotTanks.Set(row, GetEntProp(tank, Prop_Data, "m_iMaxHealth"), AOT_TANK_COL_BASE);
    g_AotTanks.Set(row, 1.0, AOT_TANK_COL_SCALE);
    ApplyAotTankScale(tank, row, true);
}

// The scale for who is playing now; nothing to do when it has not changed
// since the last time, except at the spawn, which is always logged.
void ApplyAotTankScale(int tank, int row, bool spawn)
{
    int players;
    float server = 1.0;
    float scale = 1.0;
    if (IsAotTankScaled())
    {
        players = CountAotTankFoes(tank);
        server = GetAotTankServerScale();
        scale = GetAotTankHealthScale(players, server);
    }
    float applied = g_AotTanks.Get(row, AOT_TANK_COL_SCALE);
    if (!spawn && FloatAbs(scale - applied) < 0.0001)
    {
        return;
    }
    int base = g_AotTanks.Get(row, AOT_TANK_COL_BASE);
    int oldMax = GetEntProp(tank, Prop_Data, "m_iMaxHealth");
    int max = GetAotTankScaledHealth(base, scale);
    int health = GetAotTankRescaledHealth(GetEntProp(tank, Prop_Data, "m_iHealth"), oldMax, max);
    SetEntProp(tank, Prop_Data, "m_iMaxHealth", max);
    SetEntProp(tank, Prop_Data, "m_iHealth", health);
    g_AotTanks.Set(row, scale, AOT_TANK_COL_SCALE);
    float damage = IsAotTankScaled() ? GetAotTankDamageScale(players, server) : 1.0;
    LogMessage("AOT: Tank health x%.2f and damage x%.2f for %d human%s and the server's x%.2f (%s): %d of %d health, base %d",
        scale, damage, players, players == 1 ? "" : "s", server, spawn ? "spawn" : "change", health, max, base);
    AotTrace("aot_tank_scale", "why=%s players=%d server=%.2f scale=%.4f damage=%.4f health=%d max=%d base=%d",
        spawn ? "spawn" : "change", players, server, scale, damage, health, max, base);
    if (IsAotTankScaled())
    {
        TellAotTankHealth(spawn, health, max, players, server);
    }
}

// The chat line; a server with a multiplier (x10, x1000 or its own) names it.
static void TellAotTankHealth(bool spawn, int health, int max, int players, float server)
{
    if (server == 1.0)
    {
        if (spawn)
        {
            AotChatAll("A Tank is coming! Health: %d of %d. Players: %d", health, max, players);
            return;
        }
        AotChatAll("The Tank's health changes: %d of %d. Players: %d", health, max, players);
        return;
    }
    char times[16];
    if (g_CvarAotTankServerScale.FloatValue > 0.0)
    {
        FormatEx(times, sizeof(times), "x%.1f", server);
    }
    else
    {
        strcopy(times, sizeof(times), IsAotTankModOn("tf2x1000_enabled") ? "x1000" : "x10");
    }
    if (spawn)
    {
        AotChatAll("A Tank is coming! Health: %d of %d. Players: %d. Server: %s", health, max, players, times);
        return;
    }
    AotChatAll("The Tank's health changes: %d of %d. Players: %d. Server: %s", health, max, players, times);
}

// A Tank's hit (it, or what it fired) on a player or building: true when
// the damage was scaled.
bool ScaleAotTankDamage(int attacker, int inflictor, float &damage)
{
    int tank = IsAotTankEntity(inflictor) ? inflictor : (IsAotTankEntity(attacker) ? attacker : -1);
    if (tank == -1 || !IsAotTankScaled())
    {
        return false;
    }
    float scale = GetAotTankDamageScale(CountAotTankFoes(tank), GetAotTankServerScale());
    if (scale == 1.0)
    {
        return false;
    }
    damage *= scale;
    return true;
}

static bool IsAotTankEntity(int entity)
{
    if (entity <= MaxClients || !IsValidEntity(entity))
    {
        return false;
    }
    char classname[16];
    GetEntityClassname(entity, classname, sizeof(classname));
    return StrEqual(classname, "tank_boss");
}
