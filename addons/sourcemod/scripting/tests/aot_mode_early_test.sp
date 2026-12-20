// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Unit test of a mode set before the map has its gamerules (aot/humans.inc,
// issue #62): a host plugin that sets aot_mode or calls AOT_SetMode while
// plugins load must not make aot.smx throw "Gamerules lookup failed". Not part
// of the release: CI compiles it, and tools/host-check.ts installs it before
// the test server starts, so it loads with AOT at the first map, before that
// map's entities exist. It switches the mode away and back (the server keeps
// its mode), and once the map's configs have run checks that AOT plays the
// mode aot_mode names. It prints
//   [UNITTEST] mode_early cases=<run> failed=<failed>
// after one line for each case that failed:
//   [UNITTEST] mode_early FAIL <case>: <what happened>
// An error thrown inside aot.smx fails the host check on its own (its
// "Blaming: aot.smx" line).
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <aot>

public Plugin myinfo =
{
    name = "AOT early mode unit test",
    author = "Attack on Teufort contributors",
    description = "Sets the AOT mode before the map loads, as a host plugin may",
    version = "1.0",
    url = "https://github.com/AttackonTeufort/AOT"
};

int g_Cases;
int g_Failed;
bool g_Done;

void Expect(const char[] name, bool passed, const char[] detail)
{
    g_Cases++;
    if (!passed)
    {
        g_Failed++;
        PrintToServer("[UNITTEST] mode_early FAIL %s: %s", name, detail);
    }
}

AOT_Mode ParseMode(const char[] value)
{
    if (StrEqual(value, "defend", false) || StrEqual(value, "0"))
    {
        return AOT_Mode_Defend;
    }
    if (StrEqual(value, "mixed", false) || StrEqual(value, "1"))
    {
        return AOT_Mode_Mixed;
    }
    return AOT_Mode_Team;
}

public void OnAllPluginsLoaded()
{
    // Loaded with a map already up (a plugin reload) the sets below still
    // run, they just do not test the early path; say so rather than fail.
    if (FindEntityByClassname(-1, "tf_gamerules") != -1)
    {
        PrintToServer("[UNITTEST] mode_early note: loaded after the map's gamerules exist, so this run does not test an early set");
    }
    bool natives = GetFeatureStatus(FeatureType_Native, "AOT_SetMode") == FeatureStatus_Available;
    Expect("AOT's natives", natives, "AOT_SetMode is not available");

    ConVar mode = FindConVar("aot_mode");
    Expect("aot_mode exists", mode != null, "no aot_mode cvar");
    if (mode != null)
    {
        // As a host plugin's OnAllPluginsLoaded may: away and back, so the
        // server keeps the mode it is set to.
        char value[16];
        mode.GetString(value, sizeof(value));
        mode.SetString(ParseMode(value) == AOT_Mode_Defend ? "team" : "defend");
        mode.SetString(value);
    }
    if (natives)
    {
        AOT_Mode now = AOT_GetMode();
        AOT_SetMode(now == AOT_Mode_Mixed ? AOT_Mode_Defend : AOT_Mode_Mixed);
        AOT_SetMode(now);
    }
}

public void OnConfigsExecuted()
{
    if (!g_Done)
    {
        // After AOT's own OnConfigsExecuted, whichever plugin runs first.
        CreateTimer(0.1, Timer_Check, _, TIMER_FLAG_NO_MAPCHANGE);
    }
}

public Action Timer_Check(Handle timer)
{
    if (g_Done)
    {
        return Plugin_Stop;
    }
    g_Done = true;
    ConVar mode = FindConVar("aot_mode");
    if (mode != null && GetFeatureStatus(FeatureType_Native, "AOT_GetMode") == FeatureStatus_Available)
    {
        char value[16];
        mode.GetString(value, sizeof(value));
        char detail[96];
        Format(detail, sizeof(detail), "AOT plays mode %d, aot_mode is \"%s\"", AOT_GetMode(), value);
        Expect("the map plays aot_mode", AOT_GetMode() == ParseMode(value), detail);
    }
    PrintToServer("[UNITTEST] mode_early cases=%d failed=%d", g_Cases, g_Failed);
    LogMessage("[UNITTEST] mode_early cases=%d failed=%d", g_Cases, g_Failed);
    return Plugin_Stop;
}
