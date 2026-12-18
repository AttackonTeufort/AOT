// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_SCALE_MATH_INCLUDED
    #endinput
#endif
#define _AOT_TANK_SCALE_MATH_INCLUDED

// AOT Tank: how much a Tank's health and damage are scaled, for the humans
// fighting it and for the server's weapon mod
// (github.com/AttackonTeufort/AOT/issues/14). Arithmetic only, no game state:
// the plugin (tank_scale.inc) and its unit test (tests/aot_tank_scale_test.sp)
// both include it.
//
// Players: six humans play a mission as it was made, as for the robots on
// titan's mvm_ maps (titan-mvm/scale.sp, titantf/titan#615). Each one fewer
// takes AOT_TANK_SCALE_LESS off health and damage, each one more adds
// AOT_TANK_SCALE_MORE to health. No humans at all leaves the Tank as it is.
//
// Server: a weapon mod makes every hit far stronger, so a Tank of mission
// health falls in seconds. Its health and damage are multiplied by about what
// the mod multiplies a weapon's damage by: most weapons in tf2x1000's
// configs/x1000.default.txt get "damage bonus" 11 (+1000%), most in tf2x10's
// configs/x10.default.txt 1.1 (+10%).

#define AOT_TANK_SCALE_BASE 6
#define AOT_TANK_SCALE_LESS 0.1
#define AOT_TANK_SCALE_MORE 0.1
#define AOT_TANK_SERVER_X10 1.1
#define AOT_TANK_SERVER_X1000 11.0
// TF2 keeps health in an int; this keeps a scaled Tank far from its end.
#define AOT_TANK_SCALE_MOST_HEALTH 100000000

// Health for this many humans against the Tank.
stock float GetAotTankPlayerHealthScale(int players)
{
    if (players <= 0)
    {
        return 1.0;
    }
    if (players < AOT_TANK_SCALE_BASE)
    {
        return 1.0 - float(AOT_TANK_SCALE_BASE - players) * AOT_TANK_SCALE_LESS;
    }
    return 1.0 + float(players - AOT_TANK_SCALE_BASE) * AOT_TANK_SCALE_MORE;
}

// Damage for this many humans: less below six, never more.
stock float GetAotTankPlayerDamageScale(int players)
{
    if (players <= 0 || players >= AOT_TANK_SCALE_BASE)
    {
        return 1.0;
    }
    return 1.0 - float(AOT_TANK_SCALE_BASE - players) * AOT_TANK_SCALE_LESS;
}

// The server's multiplier: a setting above 0 is used as it is, else the
// weapon mod that is on (x1000 before x10), else 1.
stock float GetAotTankServerScaleFor(bool x10, bool x1000, float setting)
{
    if (setting > 0.0)
    {
        return setting;
    }
    if (x1000)
    {
        return AOT_TANK_SERVER_X1000;
    }
    return x10 ? AOT_TANK_SERVER_X10 : 1.0;
}

stock float GetAotTankHealthScale(int players, float server)
{
    return server * GetAotTankPlayerHealthScale(players);
}

stock float GetAotTankDamageScale(int players, float server)
{
    return server * GetAotTankPlayerDamageScale(players);
}

// A Tank's most health: its base times the scale, at least 1.
stock int GetAotTankScaledHealth(int base, float scale)
{
    float scaled = float(base) * scale;
    if (scaled >= float(AOT_TANK_SCALE_MOST_HEALTH))
    {
        return AOT_TANK_SCALE_MOST_HEALTH;
    }
    int health = RoundToNearest(scaled);
    return health < 1 ? 1 : health;
}

// Its health when its most health changes mid-wave: the same share of it, so
// players who join or leave never heal or hurt it. A Tank still alive keeps
// at least 1.
stock int GetAotTankRescaledHealth(int health, int oldMax, int newMax)
{
    if (health <= 0)
    {
        return health;
    }
    if (oldMax <= 0)
    {
        return newMax;
    }
    int now = RoundToNearest(float(health) / float(oldMax) * float(newMax));
    if (now > newMax)
    {
        now = newMax;
    }
    return now < 1 ? 1 : now;
}
