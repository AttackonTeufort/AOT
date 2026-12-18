// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Unit test of the Tank's health and damage scale (aot/tank_scale_math.inc,
// github.com/AttackonTeufort/AOT/issues/14). Not part of the release: CI
// compiles it, and tools/host-check.ts loads it on the test server, where it
// runs every case once as it loads and prints
//   [UNITTEST] tank_scale cases=<run> failed=<failed>
// after one line for each case that failed:
//   [UNITTEST] tank_scale FAIL <case>: got <value>, want <value>
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include "../aot/tank_scale_math.inc"

public Plugin myinfo =
{
    name = "AOT Tank scale unit test",
    author = "Attack on Teufort contributors",
    description = "Checks the Tank health and damage formula",
    version = "1.0",
    url = "https://github.com/AttackonTeufort/AOT"
};

int g_Cases;
int g_Failed;

void ExpectFloat(const char[] name, float got, float want)
{
    g_Cases++;
    if (FloatAbs(got - want) > 0.0001)
    {
        g_Failed++;
        PrintToServer("[UNITTEST] tank_scale FAIL %s: got %.4f, want %.4f", name, got, want);
    }
}

void ExpectInt(const char[] name, int got, int want)
{
    g_Cases++;
    if (got != want)
    {
        g_Failed++;
        PrintToServer("[UNITTEST] tank_scale FAIL %s: got %d, want %d", name, got, want);
    }
}

public void OnPluginStart()
{
    // Players: six play the mission as made; each one fewer takes a tenth off
    // health and damage, each one more adds a tenth of health.
    ExpectFloat("health, no humans", GetAotTankPlayerHealthScale(0), 1.0);
    ExpectFloat("health, 1 human", GetAotTankPlayerHealthScale(1), 0.5);
    ExpectFloat("health, 3 humans", GetAotTankPlayerHealthScale(3), 0.7);
    ExpectFloat("health, 6 humans", GetAotTankPlayerHealthScale(6), 1.0);
    ExpectFloat("health, 10 humans", GetAotTankPlayerHealthScale(10), 1.4);
    ExpectFloat("health, 24 humans", GetAotTankPlayerHealthScale(24), 2.8);
    ExpectFloat("damage, no humans", GetAotTankPlayerDamageScale(0), 1.0);
    ExpectFloat("damage, 1 human", GetAotTankPlayerDamageScale(1), 0.5);
    ExpectFloat("damage, 3 humans", GetAotTankPlayerDamageScale(3), 0.7);
    ExpectFloat("damage, 10 humans", GetAotTankPlayerDamageScale(10), 1.0);

    // Server: the setting, else the weapon mod, x1000 first.
    ExpectFloat("server, no mod", GetAotTankServerScaleFor(false, false, 0.0), 1.0);
    ExpectFloat("server, x10", GetAotTankServerScaleFor(true, false, 0.0), 1.1);
    ExpectFloat("server, x1000", GetAotTankServerScaleFor(false, true, 0.0), 11.0);
    ExpectFloat("server, x10 and x1000", GetAotTankServerScaleFor(true, true, 0.0), 11.0);
    ExpectFloat("server, set to 5 on x1000", GetAotTankServerScaleFor(false, true, 5.0), 5.0);
    ExpectFloat("server, set to 1 on x1000", GetAotTankServerScaleFor(false, true, 1.0), 1.0);

    // Both together.
    ExpectFloat("health, x1 and 3 humans", GetAotTankHealthScale(3, 1.0), 0.7);
    ExpectFloat("health, x1000 and 10 humans", GetAotTankHealthScale(10, 11.0), 15.4);
    ExpectFloat("damage, x1000 and 3 humans", GetAotTankDamageScale(3, 11.0), 7.7);
    ExpectFloat("damage, x1000 and 10 humans", GetAotTankDamageScale(10, 11.0), 11.0);
    ExpectInt("most health, 20000 at x1 and 3 humans", GetAotTankScaledHealth(20000, GetAotTankHealthScale(3, 1.0)), 14000);
    ExpectInt("most health, 20000 at x1000 and 10 humans", GetAotTankScaledHealth(20000, GetAotTankHealthScale(10, 11.0)), 308000);
    ExpectInt("most health, never under 1", GetAotTankScaledHealth(0, 11.0), 1);
    ExpectInt("most health, capped", GetAotTankScaledHealth(50000000, 11.0), AOT_TANK_SCALE_MOST_HEALTH);

    // Players join or leave mid-wave: the Tank keeps its share of health.
    ExpectInt("half health, most doubled", GetAotTankRescaledHealth(5000, 10000, 20000), 10000);
    ExpectInt("half health, most to x11", GetAotTankRescaledHealth(7000, 14000, 154000), 77000);
    ExpectInt("a dead Tank stays dead", GetAotTankRescaledHealth(0, 10000, 20000), 0);
    ExpectInt("an alive Tank keeps 1", GetAotTankRescaledHealth(1, 10000, 100), 1);
    ExpectInt("never over the most", GetAotTankRescaledHealth(12000, 10000, 20000), 20000);
    ExpectInt("no most before", GetAotTankRescaledHealth(500, 0, 20000), 20000);

    PrintToServer("[UNITTEST] tank_scale cases=%d failed=%d", g_Cases, g_Failed);
    LogMessage("[UNITTEST] tank_scale cases=%d failed=%d", g_Cases, g_Failed);
}
