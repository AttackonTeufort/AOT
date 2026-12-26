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
    NavWorkMapStart();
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

// How long TF2 holds the server up when it works out the nav mesh again
// (github.com/titantf/titan/issues/2457), and whether AOT did the part it takes
// out of that frame (its nav_lookouts.inc):
//   [HOSTCHECK] NAVWORK map=<map> times=<how often TF2 did it since the mission
//               loaded, -1 not found> longest=<ms, the longest one>
//               started=<works AOT took over> done=<works it finished>
//               areas=<areas of the last one>
#define NAVWORK_GAMEDATA "aot_host_check.games"
#define NAVWORK_FUNCTION "CTFNavMesh::RecomputeInternalData"

DynamicDetour g_NavWorkDetour;
Profiler g_NavWorkClock;
int g_NavWorkTimes;
float g_NavWorkLongest;
int g_NavWorkStarted;
int g_NavWorkDone;
int g_NavWorkAreas;

// The function's name goes into a gamedata file of the check's own: AOT itself
// does not need it.
void InitNavWork()
{
    g_NavWorkClock = new Profiler();
    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), "gamedata/%s.txt", NAVWORK_GAMEDATA);
    File file = OpenFile(path, "w");
    if (file == null)
    {
        return;
    }
    // One thing a line: SourceMod reads no more than that.
    file.WriteLine("\"Games\"\n{\n\"tf\"\n{\n\"Signatures\"\n{\n\"%s\"\n{", NAVWORK_FUNCTION);
    file.WriteLine("\"library\" \"server\"\n\"linux\" \"@_ZN10CTFNavMesh21RecomputeInternalDataEv\"\n}\n}\n}\n}");
    delete file;
    GameData data = new GameData(NAVWORK_GAMEDATA);
    Address work = data != null ? data.GetMemSig(NAVWORK_FUNCTION) : Address_Null;
    delete data;
    if (work == Address_Null)
    {
        return;
    }
    g_NavWorkDetour = new DynamicDetour(work, CallConv_THISCALL, ReturnType_Void, ThisPointer_Ignore);
    g_NavWorkDetour.Enable(Hook_Pre, OnNavWork);
    g_NavWorkDetour.Enable(Hook_Post, OnNavWorkPost);
}

public MRESReturn OnNavWork()
{
    g_NavWorkClock.Start();
    return MRES_Ignored;
}

public MRESReturn OnNavWorkPost()
{
    g_NavWorkClock.Stop();
    float ms = g_NavWorkClock.Time * 1000.0;
    // Before the mission no player is there yet.
    if (g_Mission)
    {
        g_NavWorkTimes++;
        g_NavWorkLongest = ms > g_NavWorkLongest ? ms : g_NavWorkLongest;
    }
    return MRES_Ignored;
}

void NavWorkMapStart()
{
    g_NavWorkTimes = 0;
    g_NavWorkLongest = 0.0;
    g_NavWorkStarted = 0;
    g_NavWorkDone = 0;
    g_NavWorkAreas = 0;
}

void NavSawTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "nav_generate"))
    {
        NavSawBuild(detail);
    }
    else if (StrEqual(kind, "aot_nav_lookouts"))
    {
        bool done = StrContains(detail, "state=done") != -1;
        g_NavWorkStarted += done ? 0 : 1;
        g_NavWorkDone += done ? 1 : 0;
        g_NavWorkAreas = StringToInt(detail[6]);
    }
}

void PrintNavWork(const char[] map)
{
    PrintToServer("[HOSTCHECK] NAVWORK map=%s times=%d longest=%.1f started=%d done=%d areas=%d", map, g_NavWorkDetour != null ? g_NavWorkTimes : -1, g_NavWorkLongest, g_NavWorkStarted, g_NavWorkDone, g_NavWorkAreas);
}
