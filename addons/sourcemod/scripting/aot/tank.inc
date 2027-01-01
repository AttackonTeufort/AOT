// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TANK_INCLUDED
    #endinput
#endif
#define _AOT_TANK_INCLUDED

// AOT: Tanks on normal maps. State, setup and round events.
// Included from aot.sp.

// Tanks on AOT maps (Mann vs. Machine on normal maps).
//
// A Tank from a mission follows a chain of path_track entities: it starts at
// the node the mission names (StartingPathTrackNode), walks each node's
// "next" and plays its deploy animation at the end, which fires the
// mission's OnBombDroppedOutput. A normal map has no such chain, so AOT
// makes one, of its own nodes, before a Tank can spawn. Tanks run only on
// payload maps (owner, 1 Dec 2026), so the chain is the cart's own track,
// from the team_train_watcher's start node to its goal node, the branch that
// reaches the goal. The track is copied, not used: the Tank fires every
// node's OnPass (CTFTankBoss calls InputPass on each node it reaches), and on
// the cart's own nodes that would run the map's cart logic. Disabled nodes
// and switched branches of the map never stop a copy.
// Every StartingPathTrackNode name the mission uses becomes a node at the
// start of that chain. A map with no route (every map that is not payload)
// runs its mission without Tank squads: each is a giant before TF2 reads the
// mission (mission_tanks.inc). A Tank that comes anyway (a mission AOT could
// not rewrite, a plugin's) is removed as it spawns, with one log line, and
// the wave goes on without it.
//
// The relays a mission names for its Tanks (OnBombDroppedOutput,
// OnKilledOutput, usually boss_deploy_relay and boss_dead_relay) are MvM map
// entities. AOT makes the missing ones. A Tank that deploys its bomb wins
// the round for BLU, which MvM turns into a lost wave, as a robot carrying
// the intel home or capturing the last point does on AOT.
//
// The payload cart while a Tank is out: the Tank is the payload. The cart is
// hidden, made non-solid and cannot be pushed until the last Tank is gone.
// Both start on the same track, so the Tank would spawn inside the cart, and
// a func_tracktrain that a Tank blocks crushes the Tank at once. Stop that
// Tank (github.com/akowald/StopThatTank) faces the same and also makes the
// cart's props non-solid and stops the crush damage. AOT does not drive
// the cart along with the Tank as that plugin does: on AOT the wave, not the
// cart, decides the round.

#define AOT_TANK_NODE "aot_tank_path_"
#define AOT_TANK_MAX_NODES 200
#define AOT_TANK_MAX_TRACK 1024
// The Tank counts a node as reached within 20 units; nodes closer than this
// to the one before add nothing.
#define AOT_TANK_NODE_SPACING 48.0
// Seconds in which a Tank does not get AOT_TANK_STEP units nearer its next
// node before it is moved on to it.
#define AOT_TANK_STUCK_AFTER 8.0
#define AOT_TANK_STEP 16.0
// A Tank this far above or below the track near it has left the track: TF2's
// Tank climbs onto a low roof over the rails (pl_permafrost) or drops off a
// bridge (pl_thundermountain). After this many seconds off the track it is
// put back on the track at its next node.
#define AOT_TANK_OFF_TRACK 128.0
#define AOT_TANK_OFF_TRACK_AFTER 2.0
// Seconds a Tank may sit at the end of its route before BLU is given the
// round anyway (its deploy animation takes about 8 seconds).
#define AOT_TANK_DEPLOY_GRACE 20.0
// A map can turn its cart's watcher on 1 to 1.2 seconds into the round
// (map_mode_round.inc: pl_chilly, pl_terror_event). If the first look found a
// payload map with no watcher on yet, look once more after this.
#define AOT_TANK_LATE_ROUTE_DELAY 1.5

char g_AotTankMap[PLATFORM_MAX_PATH];
char g_AotTankPopfile[AOT_MAX_MISSION];
StringMap g_AotTankStartNames;
// The mission sends a Tank: only then is the route planned ahead of one.
bool g_AotTankInMission;
StringMap g_AotTankBombTargets;
StringMap g_AotTankKilledTargets;
// The route of this map: float[3] points, start to end. A payload route is
// planned again each round, since a stage map moves on to another track.
ArrayList g_AotTankRoute;
bool g_AotTankRoutePlanned;
bool g_AotTankRoutePayload;
char g_AotTankRouteKind[32];
int g_AotTankChainHead = INVALID_ENT_REFERENCE;
bool g_AotTankSkipLogged;
// Tanks alive: [reference, index of the node it passed last, last progress time,
// time at the end, time it left the track, least distance to the next node]
ArrayList g_AotTanks;
bool g_AotTankDeployHandled;
// The hidden cart and what was changed on it: [reference, solid type (-1 a
// trigger, -2 a particle effect), render mode, was disabled / was on]
ArrayList g_AotTankCartParts;

void InitAotTank()
{
    g_AotTankStartNames = new StringMap();
    g_AotTankBombTargets = new StringMap();
    g_AotTankKilledTargets = new StringMap();
    g_AotTankRoute = new ArrayList(3);
    // ref, node, progress time, end time, off-track time, least left, base health, scale (tank_scale.inc)
    g_AotTanks = new ArrayList(8);
    g_AotTankCartParts = new ArrayList(4);
    HookEventEx("teamplay_round_start", Event_AotTankRoundStart, EventHookMode_PostNoCopy);
    HookEventEx("mvm_begin_wave", Event_AotTankWaveBegin, EventHookMode_PostNoCopy);
    InitAotTankSize();
    InitAotTankScale();
    RegAdminCmd("sm_aot_tank_route", CommandAotTankRoute, ADMFLAG_GENERIC, "Show the AOT Tank route of this map");
}

bool IsAotTankWanted()
{
    return g_AotRuntime && !IsAotMvmMap();
}

// A map or a mission loads: its file can have changed since it was read, so
// the names are read again.
void ForgetAotTankMission()
{
    g_AotTankMap[0] = '\0';
}

// The cached names and route belong to one map and one mission.
void SyncAotTankMap()
{
    if (StrEqual(g_AotTankMap, g_AotMap) && StrEqual(g_AotTankPopfile, g_AotPopfile))
    {
        return;
    }
    strcopy(g_AotTankMap, sizeof(g_AotTankMap), g_AotMap);
    strcopy(g_AotTankPopfile, sizeof(g_AotTankPopfile), g_AotPopfile);
    g_AotTankStartNames.Clear();
    g_AotTankInMission = false;
    g_AotTankBombTargets.Clear();
    g_AotTankKilledTargets.Clear();
    g_AotTankRoute.Clear();
    g_AotTankRoutePlanned = false;
    g_AotTankRoutePayload = false;
    g_AotTankRouteKind[0] = '\0';
    g_AotTankChainHead = INVALID_ENT_REFERENCE;
    g_AotTanks.Clear();
    g_AotTankCartParts.Clear();
    if (g_AotPopfile[0] != '\0')
    {
        char loadName[AOT_MAX_MISSION];
        AOT_GetPopfileLoadName(g_AotMap, g_AotPopfile, loadName, sizeof(loadName));
        // Off payload maps TF2 runs the mission's copy without Tanks (mission_tanks.inc).
        char adapted[AOT_MAX_MISSION];
        FormatEx(adapted, sizeof(adapted), "%s/%s", AOT_NO_TANK_FOLDER, loadName);
        ReadAotTankNames(StrEqual(g_AotAskedPopfile, adapted, false) ? adapted : loadName);
    }
}

// ---- Events ------------------------------------------------------------------------

public void Event_AotTankRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    // TF2 deleted every entity AOT made; the chain is made again once the
    // round's entities are in place.
    g_AotTankChainHead = INVALID_ENT_REFERENCE;
    g_AotTankDeployHandled = false;
    g_AotTankSkipLogged = false;
    if (g_AotTanks != null)
    {
        g_AotTanks.Clear();
        g_AotTankCartParts.Clear();
        // The round's cart and watcher are new (tank_cart.inc).
        ResetAotTankCartRide();
    }
    if (g_AotTankRoutePayload)
    {
        g_AotTankRoutePlanned = false;
    }
    CreateTimer(1.0, Timer_AotTankEnsure, _, TIMER_FLAG_NO_MAPCHANGE);
}

public void Event_AotTankWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    g_AotTankDeployHandled = false;
    g_AotTankSkipLogged = false;
    ForgetAotTankLanding();
    if (g_AotTankRoutePlanned && g_AotTankRoutePayload && g_AotTankRoute.Length < 2 && FindAotPayloadWatcher() != -1)
    {
        ReplanAotTankRoute();
    }
    else
    {
        EnsureAotTankWorldAhead();
    }
}

public Action Timer_AotTankEnsure(Handle timer)
{
    EnsureAotTankWorldAhead();
    if (g_AotTankRoutePlanned && g_AotTankInMission && g_AotTankRoutePayload && g_AotTankRoute.Length < 2)
    {
        CreateTimer(AOT_TANK_LATE_ROUTE_DELAY, Timer_AotTankEnsureLate, _, TIMER_FLAG_NO_MAPCHANGE);
    }
    return Plugin_Stop;
}

public Action Timer_AotTankEnsureLate(Handle timer)
{
    if (g_AotTankRoutePlanned && g_AotTankInMission && g_AotTankRoutePayload && g_AotTankRoute.Length < 2 && FindAotPayloadWatcher() != -1)
    {
        ReplanAotTankRoute();
    }
    return Plugin_Stop;
}

// The route ahead of a Tank, only for a mission that sends one. A Tank that
// comes anyway (a plugin's) still gets its route as it spawns.
void EnsureAotTankWorldAhead()
{
    if (!IsAotTankWanted())
    {
        return;
    }
    SyncAotTankMap();
    if (g_AotTankInMission)
    {
        EnsureAotTankWorld();
    }
}
