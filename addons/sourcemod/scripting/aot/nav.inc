// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_NAV_INCLUDED
    #endinput
#endif
#define _AOT_NAV_INCLUDED

#include "nav_reach.inc"

// AOT: the navigation mesh a map needs before it can run as AOT.
// Included from aot.sp.
//
// Robots walk on the map's navigation mesh (maps/<map>.nav). TF2 ships one
// for fewer than fifty of its maps, so most stock maps, and most community
// maps, have none. Without it the robots stand in their spawn, so a map with
// a mission but no mesh loads as the normal map instead.
//
// With aot_nav_generate on, AOT makes the mesh itself the first time such a
// map runs on an empty server: TF2's nav_generate, which is a cheat command,
// so sv_cheats is on while it runs. It takes a few minutes, in which the
// server does nothing else; TF2 saves the mesh and loads the map again, now
// as AOT, and AOT puts sv_cheats back as it was. With humans on the server it
// waits until they have left. A mesh made once stays in maps/.
//
// A mesh that misses the robots' spawns is no better than none, and one that
// misses the humans' spawns, or a later stage, is poor: they are made again
// (nav_reach.inc).
//
// TF2 ends nav_generate with a change to the same map, and SourceMod turns
// every such change into one to sm_nextmap when that is set (as nextmap.smx
// sets it from the map cycle). So sm_nextmap names the current map while the
// mesh is made, and gets its old value back when the map has loaded again.

ConVar g_CvarAotNavGenerate;
ConVar g_CvarCheats;
ConVar g_CvarNextMap;
// An empty server sleeps: its clock stands still and no gate opens. So it is
// kept awake from the gates to the end of nav_generate.
ConVar g_CvarSleep;
bool g_AotNavAwake;
// sm_nextmap before AOT pointed it at the current map.
char g_AotNavNextMapBefore[PLATFORM_MAX_PATH];
// The mesh of this map should be made (again), starting at the robots' spawn.
bool g_AotNavWanted;
// Where the robots start, on BLU (0) and on RED (1): the server's first map
// loads before aot.cfg says which side they are on.
bool g_AotNavSeeded[2];
float g_AotNavSeed[2][3];
bool g_AotNavRobotsRed;
char g_AotNavRaw[PLATFORM_MAX_PATH];
// The robots of the other side could walk too: the mesh reaches where they
// would start (side_live.inc).
bool g_AotNavOtherSide;
bool g_AotNavGatesOpen;
// In real seconds: the game's clock stands still while the server sleeps.
float g_NextAotNavAt;
// AOT turned sv_cheats on to make a mesh: the value to put back.
bool g_AotNavGenerating;
int g_AotNavCheatsBefore;
float g_AotNavStartedAt;
// A mesh that does not come within this many seconds is given up on, and
// sv_cheats goes back, until the map loads again.
#define AOT_NAV_GIVE_UP 1800.0
// While the mesh is made sv_cheats is on, so nobody may join until it is done
// (github.com/AttackonTeufort/AOT/issues/86). Refusals are logged this often.
#define AOT_NAV_REFUSED "Server is preparing this map, try again in a few minutes"
#define AOT_NAV_REFUSED_LOG 10.0
float g_AotNavRefusedLogAt;
#define AOT_NAV_LOOK 5.0
// The setup gates get this long to open.
#define AOT_NAV_GATES 10.0
// TF2 works out which areas of the mesh see each other, up to 6000 units apart
// (nav_max_view_distance). On zi_murky, with 6,800 areas, the server dies as it
// starts on that (#15), so there it looks no further than this.
#define AOT_NAV_VIEW_CVAR "nav_max_view_distance"
#define AOT_NAV_VIEW_SHORT 1500.0
float g_AotNavViewBefore = -1.0;

void InitAotNav()
{
    g_CvarAotNavGenerate = CreateConVar("aot_nav_generate", "1", "Make the navigation mesh of an AOT map that has none, while nobody is on the server (turns sv_cheats on for those minutes)", _, true, 0.0, true, 1.0);
    g_CvarCheats = FindConVar("sv_cheats");
    g_CvarNextMap = FindConVar("sm_nextmap");
    g_CvarSleep = FindConVar("tf_allow_server_hibernation");
}

// Whether the loading map has a mesh, in maps/ or in TF2's own files. raw is
// the name the engine loads (a Workshop map's "workshop/<name>.ugc<id>").
bool HasAotNavMesh(const char[] raw)
{
    char path[PLATFORM_MAX_PATH];
    return FindNavFile(raw, path, sizeof(path));
}

// At OnMapInit: a mesh that AOT made has loaded the map again, so sv_cheats
// goes back as it was. Also when the server moved on to another map.
void FinishAotNavGenerate()
{
    g_AotNavWanted = false;
    g_AotNavSeeded[0] = false;
    g_AotNavSeeded[1] = false;
    g_AotNavGatesOpen = false;
    g_NextAotNavAt = 0.0;
    KeepAotNavAwake(false);
    if (!g_AotNavGenerating)
    {
        return;
    }
    // The server's own settings first: players may join once the flag is off.
    if (g_CvarCheats != null)
    {
        g_CvarCheats.SetInt(g_AotNavCheatsBefore);
    }
    if (g_CvarNextMap != null)
    {
        g_CvarNextMap.SetString(g_AotNavNextMapBefore);
    }
    ShortenAotNavView(false);
    g_AotNavGenerating = false;
    LogMessage("AOT: the navigation mesh build of %s is over: sv_cheats is %d again, and players may join", g_AotMap, g_CvarCheats != null ? g_CvarCheats.IntValue : 0);
}

void ShortenAotNavView(bool shorten)
{
    ConVar view = FindConVar(AOT_NAV_VIEW_CVAR);
    if (view == null)
    {
        return;
    }
    if (shorten && g_AotNavViewBefore < 0.0)
    {
        g_AotNavViewBefore = view.FloatValue;
        view.FloatValue = AOT_NAV_VIEW_SHORT;
        AotTrace("nav_view", "map=%s before=%.0f now=%.0f", g_AotMap, g_AotNavViewBefore, view.FloatValue);
    }
    else if (!shorten && g_AotNavViewBefore >= 0.0)
    {
        view.FloatValue = g_AotNavViewBefore;
        g_AotNavViewBefore = -1.0;
    }
}

// sv_cheats is on for a mesh: from the start of nav_generate until the map
// loaded again, or AOT gave up on it, or the plugin unloaded.
bool IsAotNavBuilding()
{
    return g_AotNavGenerating;
}

// Nobody joins while the mesh is made. Bots and SourceTV are the server's own.
public bool OnClientConnect(int client, char[] rejectmsg, int maxlen)
{
    if (!IsAotNavBuilding() || (IsClientConnected(client) && IsFakeClient(client)))
    {
        return true;
    }
    strcopy(rejectmsg, maxlen, AOT_NAV_REFUSED);
    float now = GetEngineTime();
    if (now >= g_AotNavRefusedLogAt)
    {
        g_AotNavRefusedLogAt = now + AOT_NAV_REFUSED_LOG;
        LogMessage("AOT: refused a connection while the navigation mesh of %s is made: \"%s\"", g_AotMap, AOT_NAV_REFUSED);
    }
    AotTrace("nav_refused", "map=%s", g_AotMap);
    return false;
}

void KeepAotNavAwake(bool awake)
{
    if (g_CvarSleep == null || awake == g_AotNavAwake)
    {
        return;
    }
    if (awake && !g_CvarSleep.BoolValue)
    {
        return;
    }
    g_AotNavAwake = awake;
    g_CvarSleep.SetBool(!awake);
}

// At OnMapInit, for a map that has a mission: false when it has no mesh, or
// one with no area where the robots start, and stays the normal map for now.
// robotsRed: the robots start in RED's base.
bool CheckAotNavMesh(const char[] raw, const char[] mapName, bool robotsRed)
{
    strcopy(g_AotNavRaw, sizeof(g_AotNavRaw), raw);
    g_AotNavOtherSide = false;
    g_AotNavWanted = false;
    g_AotNavRobotsRed = robotsRed;
    ForgetAotNavStagesMissed();
    ArrayList starts[2];
    ArrayList stages[2];
    bool known = CollectAotStarts(robotsRed, starts, stages);
    KeepAotNavSeed(robotsRed, starts[0], UseAotMapStarts(mapName, robotsRed, starts[0]) || known);
    ArrayList other = starts[1].Clone();
    KeepAotNavSeed(!robotsRed, other, UseAotMapStarts(mapName, !robotsRed, other) || other.Length > 0);
    delete other;
    bool usable = HasAotNavMesh(raw);
    if (!usable)
    {
        g_AotNavWanted = true;
        LogMessage("AOT: %s has no navigation mesh (maps/%s.nav), so it runs as the normal map. %s", mapName, raw,
            g_CvarAotNavGenerate.BoolValue ? "AOT makes one once the server is empty" : "nav_generate makes one (aot_nav_generate 1 lets AOT do it)");
    }
    else
    {
        usable = CheckAotNavStarts(raw, mapName, robotsRed, starts, stages);
    }
    for (int index = 0; index < 2; index++)
    {
        delete starts[index];
        delete stages[index];
    }
    return usable;
}

void KeepAotNavSeed(bool robotsRed, ArrayList starts, bool known)
{
    int side = robotsRed ? 1 : 0;
    g_AotNavSeeded[side] = known;
    if (known)
    {
        float at[3];
        starts.GetArray(0, at, 3);
        g_AotNavSeed[side] = at;
    }
}

// The mesh of this load covers the robots' start on the other side.
bool IsAotNavForOtherSide()
{
    return g_AotNavOtherSide;
}

// The mesh is there: false when it has no area where the robots start.
bool CheckAotNavStarts(const char[] raw, const char[] mapName, bool robotsRed, ArrayList starts[2], ArrayList stages[2])
{
    ArrayList areas = null;
    ArrayList links = null;
    char reason[128];
    if (!LoadNavFileAreas(raw, areas, links, reason, sizeof(reason)))
    {
        // TF2 may still read it.
        LogMessage("AOT: the navigation mesh of %s was not checked (%s)", mapName, reason);
        g_AotNavOtherSide = true;
        return true;
    }
    // A file with robot spawns placed by hand knows better.
    bool robots = IsAotNavAtStarts(areas, starts[0]) || HasAotMapFileSpawns(mapName);
    bool humans = IsAotNavAtStarts(areas, starts[1]);
    // After a switch of sides the robots start where the humans do now, or
    // where the map's file says.
    ArrayList other = new ArrayList(3);
    g_AotNavOtherSide = UseAotMapStarts(mapName, !robotsRed, other) ? IsAotNavAtStarts(areas, other) : (humans || (robotsRed && HasAotMapFileSpawns(mapName)));
    delete other;
    // The humans go through the stages only when they attack, now or after a
    // switch of sides.
    char missed[192];
    bool stageMissed = !HasAotMapFileSpawns(mapName) && FindAotNavStagesMissed(areas, stages, missed, sizeof(missed)) && robotsRed;
    delete areas;
    delete links;
    if (robots && humans)
    {
        if (stageMissed)
        {
            g_AotNavWanted = !HasAotNavMark(raw, AOT_NAV_MARK_STAGES);
            LogMessage("AOT: the navigation mesh of %s does not reach the robots' spawn in some of its stages (%s), so no wave is played there. %s", mapName, missed,
                !g_AotNavWanted ? "AOT already made it once; a better one must be made by hand" : (g_CvarAotNavGenerate.BoolValue ? "AOT makes a new one once the server is empty" : "aot_nav_generate 1 lets AOT make a new one"));
        }
        return true;
    }
    g_AotNavWanted = robots ? !WasAotNavMade(raw) : !WasAotNavMadeFor(raw, robotsRed);
    LogMessage("AOT: the navigation mesh of %s does not reach the %s' spawn%s. %s", mapName, robots ? "humans" : "robots",
        robots ? "" : ", where TF2 then makes no robot, so it runs as the normal map",
        !g_AotNavWanted ? "AOT already made it once; a better one must be made by hand" : (g_CvarAotNavGenerate.BoolValue ? "AOT makes a new one once the server is empty" : "aot_nav_generate 1 lets AOT make a new one"));
    return robots;
}

bool HasAotHumans()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientConnected(client) && !IsFakeClient(client) && !IsClientSourceTV(client) && !IsClientReplay(client))
        {
            return true;
        }
    }
    return false;
}

// On the shared tick, on a map with no good mesh: makes it once nobody is on.
void TickAotNav()
{
    float now = GetEngineTime();
    if (!g_AotNavWanted || now < g_NextAotNavAt)
    {
        return;
    }
    g_NextAotNavAt = now + AOT_NAV_LOOK;
    if (g_AotNavGenerating)
    {
        if (now - g_AotNavStartedAt > AOT_NAV_GIVE_UP)
        {
            LogError("AOT: nav_generate on %s did not finish in %.0f minutes; the map stays normal until it loads again", g_AotMap, AOT_NAV_GIVE_UP / 60.0);
            FinishAotNavGenerate();
        }
        return;
    }
    if (!g_CvarAotNavGenerate.BoolValue || g_CvarCheats == null || HasAotHumans())
    {
        // Their round may shut the gates again.
        g_AotNavGatesOpen = false;
        KeepAotNavAwake(false);
        return;
    }
    if (!g_AotNavGatesOpen)
    {
        g_AotNavGatesOpen = true;
        g_NextAotNavAt = now + AOT_NAV_GATES;
        KeepAotNavAwake(true);
        OpenAotNavGates();
        return;
    }
    // aot.cfg has been read by now: from where the next load's robots start.
    int humans = GetAotSettledSide();
    bool robotsRed = humans == 0 ? g_AotNavRobotsRed : humans == view_as<int>(TFTeam_Blue);
    int seeded = robotsRed ? 1 : 0;
    if (g_AotNavSeeded[seeded])
    {
        float at[3];
        at = g_AotNavSeed[seeded];
        MoveAotNavSeed(at);
    }
    MarkAotNavMade(g_AotNavRaw, robotsRed);
    g_AotNavGenerating = true;
    g_AotNavStartedAt = now;
    g_AotNavCheatsBefore = g_CvarCheats.IntValue;
    g_CvarCheats.SetInt(1);
    if (g_CvarNextMap != null)
    {
        char current[PLATFORM_MAX_PATH];
        GetCurrentMap(current, sizeof(current));
        g_CvarNextMap.GetString(g_AotNavNextMapBefore, sizeof(g_AotNavNextMapBefore));
        g_CvarNextMap.SetString(current);
    }
    LogMessage("AOT: making the navigation mesh of %s (nav_generate); the map loads again as AOT when it is done", g_AotMap);
    AotTrace("nav_generate", "map=%s", g_AotMap);
    if (StrEqual(g_AotMap, "zi_murky", false))
    {
        ShortenAotNavView(true);
    }
    ServerCommand("nav_generate");
}
