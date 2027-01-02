// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_DEFEND_SPAWN_INCLUDED
    #endinput
#endif
#define _AOT_DEFEND_SPAWN_INCLUDED

// AOT: with the humans attacking as BLU (blu_attack.inc), the robots defend.
// They spawn in RED's spawn room, which on many maps is far from the fight or
// hard to leave, so the defense never reached the cart. Here a normal robot
// spawns where real defenders would wait: at a hidden spot ahead of BLU, near
// the next checkpoint or point BLU has to take (robot_goal.inc).
//   - The spots are areas of the map's navigation mesh (stuck_exits.inc reads
//     it) that a robot can stand on and walk from to its goal, outside every
//     spawn room, within AOT_DEFEND_RANGE of the next objective and, on a
//     payload map, closer to it than the cart (never behind the cart).
//   - Each spot must be at least aot_defend_spawn_distance from every living
//     BLU human, out of their sight, and free of other players.
//   - Giants, Tanks, Sentry Busters, Engineers (their nests) and Spies (they
//     go behind the humans by themselves) keep TF2's own spawn.
//   - Any robot but a Sentry Buster still in its spawn room, or no farther than AOT_DEFEND_STILL from
//     where it spawned, after AOT_DEFEND_STUCK_AFTER seconds is moved to such
//     a spot as well.
//   - Without a spot (a map with no mesh, a CTF map) the robot stays where TF2
//     put it, and stuck.inc still frees it from its spawn room.
// RED defense (the humans on RED) is not touched. Server side only: a
// teleport at spawn, as TF2's own Engineer and Spy robots do.
// Included from aot.sp, after robot_goal.inc and stuck_exits.inc.

// Areas this close to the next objective count, at most.
#define AOT_DEFEND_RANGE 1600.0
// Not right on the objective: robots appearing on the point would look odd.
#define AOT_DEFEND_GOAL_MIN 160.0
// Away from the cart itself, so a robot never appears on BLU's pushers.
#define AOT_DEFEND_CART_MIN 700.0
// A spot this close to one given a moment ago is skipped, so a squad spreads.
#define AOT_DEFEND_SPREAD 160.0
#define AOT_DEFEND_RECENT 8
#define AOT_DEFEND_RECENT_TIME 6.0
// Random spots looked at for one robot.
#define AOT_DEFEND_TRIES 40
// The spot list is made again when the goal moved this far, or this often.
#define AOT_DEFEND_GOAL_MOVED 192.0
#define AOT_DEFEND_REBUILD 3.0
// After spawning: the wait before a robot is placed (TF2 and the mission set
// it up first), and the anti-stuck look.
#define AOT_DEFEND_PLACE_DELAY 0.25
#define AOT_DEFEND_STUCK_AFTER 10.0
#define AOT_DEFEND_STILL 128.0
// Heights a human looks at: a robot's middle and head.
#define AOT_DEFEND_SEE_LOW 36.0
#define AOT_DEFEND_SEE_HIGH 72.0

ConVar g_CvarAotDefendSpawn;
ConVar g_CvarAotDefendDistance;
// Candidate nav areas for the goal at g_AotDefendGoal.
ArrayList g_AotDefendAreas;
char g_AotDefendMap[PLATFORM_MAX_PATH];
float g_AotDefendGoal[3];
float g_AotDefendBuiltAt;

// The map ends or loads: the areas are rows of the mesh stuck_exits.inc forgets.
void ForgetAotDefendAreas()
{
    delete g_AotDefendAreas;
    g_AotDefendMap[0] = '\0';
}
float g_AotDefendRecent[AOT_DEFEND_RECENT][3];
float g_AotDefendRecentAt[AOT_DEFEND_RECENT];
int g_AotDefendRecentNext;
// Each robot's life: its userid, where and when it spawned, whether AOT placed it.
int g_AotDefendUser[MAXPLAYERS + 1];
float g_AotDefendSpawnAt[MAXPLAYERS + 1];
float g_AotDefendSpawnOrigin[MAXPLAYERS + 1][3];
bool g_AotDefendDone[MAXPLAYERS + 1];
float g_NextAotDefendTickAt;
// This wave's counts, for the wave's log line.
int g_AotDefendPlaced;
int g_AotDefendFreed;
int g_AotDefendNone;

void InitAotDefendSpawn()
{
    g_CvarAotDefendSpawn = CreateConVar("aot_defend_spawn", "1", "Humans attacking as BLU: normal robots spawn at hidden spots ahead of BLU near the next objective, and robots stuck in their spawn room for 10 seconds are moved there (0: robots spawn in their spawn room)", _, true, 0.0, true, 1.0);
    g_CvarAotDefendDistance = CreateConVar("aot_defend_spawn_distance", "1000", "Humans attacking as BLU: the least distance between a robot's forward spawn and any living BLU human", _, true, 256.0);
}

bool IsAotDefendSpawnWanted()
{
    return g_AotRuntime && g_CvarAotDefendSpawn.BoolValue && IsAotBluAttack() && IsAotWaveRunning();
}

// ---- A robot spawns -----------------------------------------------------------------

// From player_spawn (modes.inc).
void OnAotDefendSpawn(int client)
{
    if (!IsAotDefendSpawnWanted())
    {
        return;
    }
    g_AotDefendUser[client] = 0;
    CreateTimer(AOT_DEFEND_PLACE_DELAY, Timer_AotDefendPlace, GetClientUserId(client), TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_AotDefendPlace(Handle timer, int userid)
{
    int client = GetClientOfUserId(userid);
    if (client == 0 || !IsAotDefendSpawnWanted() || !IsAotRobot(client))
    {
        return Plugin_Stop;
    }
    // TF2 can send player_spawn twice for one spawn: one placement.
    if (g_AotDefendUser[client] == userid && GetGameTime() - g_AotDefendSpawnAt[client] < 1.0)
    {
        return Plugin_Stop;
    }
    g_AotDefendUser[client] = userid;
    g_AotDefendSpawnAt[client] = GetGameTime();
    GetClientAbsOrigin(client, g_AotDefendSpawnOrigin[client]);
    // A Sentry Buster walks to its sentry from wherever it is.
    g_AotDefendDone[client] = IsAotSentryBuster(client);
    if (IsAotDefendMover(client))
    {
        PlaceAotDefender(client, "spawn");
    }
    return Plugin_Stop;
}

// A normal robot: not a giant, a Sentry Buster, an Engineer or a Spy.
bool IsAotDefendMover(int client)
{
    TFClassType class = TF2_GetPlayerClass(client);
    return !IsAotGiant(client) && !IsAotSentryBuster(client) && class != TFClass_Engineer && class != TFClass_Spy;
}

// True when the robot was put at a forward spot.
bool PlaceAotDefender(int client, const char[] why)
{
    float from[3];
    float to[3];
    GetClientAbsOrigin(client, from);
    if (!FindAotDefendSpot(client, to))
    {
        g_AotDefendNone++;
        AotTrace("defend_spawn", "client=%d why=%s placed=0 x=%.0f y=%.0f z=%.0f", client, why, from[0], from[1], from[2]);
        return false;
    }
    g_AotDefendDone[client] = true;
    float still[3];
    TeleportEntity(client, to, NULL_VECTOR, still);
    // Hurtable at once, as a robot that walked out of its spawn room is.
    TF2_RemoveCondition(client, TFCond_UberchargedHidden);
    RememberAotDefendSpot(to);
    if (StrEqual(why, "spawn"))
    {
        g_AotDefendPlaced++;
    }
    else
    {
        g_AotDefendFreed++;
        LogMessage("AOT: %N stood in its spawn room on %s; moved ahead of BLU to %.0f %.0f %.0f", client, g_AotMap, to[0], to[1], to[2]);
    }
    AotTrace("defend_spawn", "client=%d why=%s placed=1 from=%.0f,%.0f,%.0f to=%.0f,%.0f,%.0f goal=%.0f,%.0f,%.0f goal_dist=%.0f", client, why,
        from[0], from[1], from[2], to[0], to[1], to[2], g_AotDefendGoal[0], g_AotDefendGoal[1], g_AotDefendGoal[2], GetVectorDistance(to, g_AotDefendGoal));
    return true;
}

// ---- Anti-stuck -----------------------------------------------------------------------

// Once a second (aot.sp): a robot not placed that is still in its spawn room,
// or hardly moved from where it spawned, after AOT_DEFEND_STUCK_AFTER seconds.
void TickAotDefendSpawn()
{
    if (!AotDue(g_NextAotDefendTickAt, 1.0) || !IsAotDefendSpawnWanted())
    {
        return;
    }
    float now = GetGameTime();
    float origin[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotClient(client) || g_AotDefendUser[client] != GetClientUserId(client) || g_AotDefendDone[client] || !IsAotRobot(client))
        {
            continue;
        }
        if (now - g_AotDefendSpawnAt[client] < AOT_DEFEND_STUCK_AFTER)
        {
            continue;
        }
        GetClientAbsOrigin(client, origin);
        // An Engineer that TF2 put at its nest stands still there to build.
        bool still = TF2_GetPlayerClass(client) != TFClass_Engineer && GetVectorDistance(origin, g_AotDefendSpawnOrigin[client]) < AOT_DEFEND_STILL;
        bool stuck = still || TF2_IsPlayerInCondition(client, TFCond_UberchargedHidden) || IsAotInTeamSpawnRoom(origin, GetClientTeam(client));
        // One look per life: a robot that walked out is on its way.
        g_AotDefendDone[client] = true;
        if (stuck)
        {
            PlaceAotDefender(client, "stuck");
        }
    }
}

// ---- The wave ------------------------------------------------------------------------

void OnAotDefendSpawnWaveEnd(const char[] eventName)
{
    if (g_AotDefendPlaced + g_AotDefendFreed + g_AotDefendNone > 0)
    {
        LogMessage("AOT: wave %d %s on %s: %d robots spawned ahead of BLU near the next objective, %d moved out of their spawn room, %d had no hidden spot",
            GetAotWave(), StrEqual(eventName, "mvm_wave_failed") ? "lost" : "ended", g_AotMap, g_AotDefendPlaced, g_AotDefendFreed, g_AotDefendNone);
        AotTrace("defend_spawn_wave", "wave=%d placed=%d freed=%d none=%d", GetAotWave(), g_AotDefendPlaced, g_AotDefendFreed, g_AotDefendNone);
    }
    g_AotDefendPlaced = 0;
    g_AotDefendFreed = 0;
    g_AotDefendNone = 0;
    delete g_AotDefendAreas;
}

// ---- The spots -----------------------------------------------------------------------

// A random usable spot for this robot; false when there is none.
bool FindAotDefendSpot(int client, float spot[3])
{
    if (!BuildAotDefendAreas() || g_AotDefendAreas.Length == 0)
    {
        return false;
    }
    float scale = GetEntPropFloat(client, Prop_Send, "m_flModelScale");
    float minimum = g_CvarAotDefendDistance.FloatValue;
    float center[3];
    int count = g_AotDefendAreas.Length;
    int tries = count < AOT_DEFEND_TRIES ? count : AOT_DEFEND_TRIES;
    int first = GetRandomInt(0, count - 1);
    // A random start, then a stride through the list: each area once.
    int stride = count > 7 && count % 7 != 0 ? 7 : 1;
    for (int attempt = 0; attempt < tries; attempt++)
    {
        int area = g_AotDefendAreas.Get((first + attempt * stride) % count);
        GetNavFileCenter(g_AotExitNav, area, center);
        center[2] += 4.0;
        if (IsAotDefendSpotRecent(center) || IsAotDefendSpotSeen(center, minimum))
        {
            continue;
        }
        if (!FindAotRobotStandAt(client, center, scale, 0.0, spot) || IsAotPlaceTaken(client, spot, scale))
        {
            continue;
        }
        return true;
    }
    return false;
}

// The areas near the next objective, ahead of the cart. False without a goal
// or a mesh.
bool BuildAotDefendAreas()
{
    float goal[3];
    if (!FindAotDefendGoal(goal))
    {
        return false;
    }
    float now = GetGameTime();
    // The areas are indexes into this map's mesh (stuck_exits.inc).
    PrepareAotExits();
    if (!StrEqual(g_AotDefendMap, g_AotMap))
    {
        delete g_AotDefendAreas;
        strcopy(g_AotDefendMap, sizeof(g_AotDefendMap), g_AotMap);
    }
    if (g_AotDefendAreas != null && GetVectorDistance(goal, g_AotDefendGoal) < AOT_DEFEND_GOAL_MOVED && now - g_AotDefendBuiltAt < AOT_DEFEND_REBUILD)
    {
        return true;
    }
    if (!LoadAotExitNav() || g_AotExitNav.Length == 0)
    {
        return false;
    }
    g_AotDefendGoal = goal;
    g_AotDefendBuiltAt = now;
    delete g_AotDefendAreas;
    g_AotDefendAreas = new ArrayList();
    float cartAt[3];
    int cart = FindAotPayloadCart();
    bool hasCart = cart != -1;
    if (hasCart)
    {
        GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", cartAt);
    }
    float cartToGoal = hasCart ? GetVectorDistance(cartAt, goal) : 0.0;
    ArrayList reach = FindAotExitReach();
    float center[3];
    // Why areas were left out, for the trace.
    int kind;
    int unreachable;
    int range;
    int behind;
    int room;
    for (int area = 0; area < g_AotExitNav.Length; area++)
    {
        if ((g_AotExitNav.Get(area, NavArea_Flags) & AOT_EXIT_NAV_AVOID) || (g_AotExitNav.Get(area, NavArea_TfFlags) & NAVFILE_TF_NO_SPAWNING)
            || GetNavFileWidth(g_AotExitNav, area) < AOT_EXIT_NAV_WIDTH)
        {
            kind++;
            continue;
        }
        if (reach != null && !reach.Get(area))
        {
            unreachable++;
            continue;
        }
        GetNavFileCenter(g_AotExitNav, area, center);
        float toGoal = GetVectorDistance(center, goal);
        if (toGoal > AOT_DEFEND_RANGE || toGoal < AOT_DEFEND_GOAL_MIN)
        {
            range++;
            continue;
        }
        if (hasCart && (toGoal >= cartToGoal || GetVectorDistance(center, cartAt) < AOT_DEFEND_CART_MIN))
        {
            behind++;
            continue;
        }
        center[2] += 4.0;
        if (IsAotInRespawnRoom(center))
        {
            room++;
            continue;
        }
        g_AotDefendAreas.Push(area);
    }
    AotTrace("defend_spawn_areas", "areas=%d of=%d kind=%d unreachable=%d range=%d behind=%d room=%d reach=%d cart=%d cart_goal=%.0f goal=%.0f,%.0f,%.0f",
        g_AotDefendAreas.Length, g_AotExitNav.Length, kind, unreachable, range, behind, room, reach != null, hasCart, cartToGoal, goal[0], goal[1], goal[2]);
    return true;
}

// The next checkpoint or point BLU has to take (robot_goal.inc); false on a
// map without one (CTF).
bool FindAotDefendGoal(float goal[3])
{
    int index = FindAotGoalPointIndex();
    if (index == -1)
    {
        return false;
    }
    // A payload checkpoint's own entity can stand anywhere (only the HUD reads
    // it); the cart takes it at a node of its track, which the watcher names.
    return FindAotCheckpointNode(index, goal) || GetAotPointGoalOrigin(index, goal);
}

// The track node where the cart takes the point with this index, from the
// team_train_watcher's linked_pathtrack_N and linked_cp_N pairs (TF2's payload
// HUD reads the same).
bool FindAotCheckpointNode(int index, float origin[3])
{
    char field[48];
    char trackName[128];
    char pointName[128];
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        for (int link = 0; link < AOT_TANK_WATCHER_LINKS; link++)
        {
            FormatEx(field, sizeof(field), "m_iszLinkedCPs[%d]", link);
            if (!HasEntProp(watcher, Prop_Data, field))
            {
                break;
            }
            GetEntPropString(watcher, Prop_Data, field, pointName, sizeof(pointName));
            int point = pointName[0] != '\0' ? FindAotEntityByName(pointName, "team_control_point") : -1;
            if (point == -1 || GetEntProp(point, Prop_Data, "m_iPointIndex") != index)
            {
                continue;
            }
            FormatEx(field, sizeof(field), "m_iszLinkedPathTracks[%d]", link);
            GetEntPropString(watcher, Prop_Data, field, trackName, sizeof(trackName));
            int node = trackName[0] != '\0' ? FindAotEntityByName(trackName, "path_track") : -1;
            if (node != -1)
            {
                GetEntPropVector(node, Prop_Data, "m_vecAbsOrigin", origin);
                return true;
            }
        }
    }
    return false;
}

// Too close to a living BLU human, or in sight of one.
bool IsAotDefendSpotSeen(const float spot[3], float minimum)
{
    float eye[3];
    float low[3];
    float high[3];
    low = spot;
    low[2] += AOT_DEFEND_SEE_LOW;
    high = spot;
    high[2] += AOT_DEFEND_SEE_HIGH;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotBluHuman(client) || !IsPlayerAlive(client))
        {
            continue;
        }
        GetClientEyePosition(client, eye);
        if (GetVectorDistance(eye, spot) < minimum || IsAotDefendLineClear(eye, low) || IsAotDefendLineClear(eye, high))
        {
            return true;
        }
    }
    return false;
}

// Nothing of the world between the two (players do not hide a spot).
bool IsAotDefendLineClear(const float from[3], const float to[3])
{
    TR_TraceRayFilter(from, to, MASK_VISIBLE, RayType_EndPoint, AotGoalGroundFilter);
    return !TR_DidHit();
}

bool IsAotDefendSpotRecent(const float spot[3])
{
    float now = GetGameTime();
    for (int slot = 0; slot < AOT_DEFEND_RECENT; slot++)
    {
        if (g_AotDefendRecentAt[slot] > 0.0 && now - g_AotDefendRecentAt[slot] < AOT_DEFEND_RECENT_TIME && now >= g_AotDefendRecentAt[slot]
            && GetVectorDistance(spot, g_AotDefendRecent[slot]) < AOT_DEFEND_SPREAD)
        {
            return true;
        }
    }
    return false;
}

void RememberAotDefendSpot(const float spot[3])
{
    g_AotDefendRecent[g_AotDefendRecentNext] = spot;
    g_AotDefendRecentAt[g_AotDefendRecentNext] = GetGameTime();
    g_AotDefendRecentNext = (g_AotDefendRecentNext + 1) % AOT_DEFEND_RECENT;
}
