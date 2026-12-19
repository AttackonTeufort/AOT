// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// A map with no navigation mesh is first given one by AOT (its nav.inc),
// with sv_cheats on, and nobody may join until the map has loaded again
// (github.com/AttackonTeufort/AOT/issues/86). No player can join the test
// server, so this calls AOT's OnClientConnect as SourceMod does for a
// connection to a free slot: once when the build starts, once after the map
// loaded again. Each prints
//   [HOSTCHECK] NAVJOIN map=<map> building=<1 while the mesh is made, 0 after>
//                       allowed=<1 let in, 0 refused, -1 not asked>
//                       cheats=<sv_cheats> msg=<the message a refused player sees>
// tools/host-check-nav.ts reads them.

// AOT is making the map's navigation mesh: the map loads again when it is
// done, so nothing is counted until then. Not reset by that reload.
bool g_NavMaking;
float g_NavStartedAt;

// AOT's nav_generate trace.
void NavSawBuild(const char[] detail)
{
    g_NavMaking = true;
    g_NavStartedAt = GetEngineTime();
    PrintToServer("[HOSTCHECK] AOT is making the navigation mesh (%s)", detail);
    AskNavJoin(true);
}

// At every map start: the map loaded again after its mesh was made.
void NavSawMapStart()
{
    if (!g_NavMaking)
    {
        return;
    }
    g_NavMaking = false;
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[HOSTCHECK] NAV map=%s seconds=%.0f", map, GetEngineTime() - g_NavStartedAt);
    AskNavJoin(false);
}

void AskNavJoin(bool building)
{
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    ConVar cheats = FindConVar("sv_cheats");
    int cheatsNow = cheats != null ? cheats.IntValue : -1;
    Handle aot = FindPluginByFile("aot.smx");
    Function connect = aot != null ? GetFunctionByName(aot, "OnClientConnect") : INVALID_FUNCTION;
    int slot = 0;
    for (int client = MaxClients; client >= 1 && slot == 0; client--)
    {
        if (!IsClientConnected(client))
        {
            slot = client;
        }
    }
    if (connect == INVALID_FUNCTION || slot == 0)
    {
        PrintToServer("[HOSTCHECK] NAVJOIN map=%s building=%d allowed=-1 cheats=%d msg=", map, building, cheatsNow);
        return;
    }
    char message[256];
    bool allowed = true;
    Call_StartFunction(aot, connect);
    Call_PushCell(slot);
    Call_PushStringEx(message, sizeof(message), SM_PARAM_STRING_COPY, SM_PARAM_COPYBACK);
    Call_PushCell(sizeof(message));
    Call_Finish(allowed);
    PrintToServer("[HOSTCHECK] NAVJOIN map=%s building=%d allowed=%d cheats=%d msg=%s", map, building, allowed, cheatsNow, allowed ? "" : message);
}
