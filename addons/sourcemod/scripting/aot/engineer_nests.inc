// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ENGINEER_NESTS_INCLUDED
    #endinput
#endif
#define _AOT_ENGINEER_NESTS_INCLUDED

// AOT: places for robot Engineers to build. TF2's Mann vs. Machine Engineer
// (CTFBotMvMEngineerIdle) only builds on an engineer nest the map marks with
// bot_hint_engineer_nest, plus a bot_hint_sentrygun and a
// bot_hint_teleporter_exit of the same name. mvm_ maps have them; a normal
// map has none, so its robot Engineers stood in place with a wrench and built
// nothing. On a normal AOT map this puts nests along the robots' way from
// their spawn to RED's, on the map's navigation mesh (reversed,
// robot_team.inc, the robots come from RED's spawns to BLU's, and BLU and RED
// swap below):
//   - the walking distance from BLU's spawns to every nav area, and from every
//     nav area on to RED's spawns, is found (include/navfile.inc); an area
//     the robots cannot walk to, or cannot walk on from, gets no nest;
//   - a nest goes on an area close to the shortest way between them, at
//     least AOT_NEST_FROM_RED from RED's spawns and AOT_NEST_FROM_BLU from
//     BLU's, AOT_NEST_SPACING apart, at most AOT_NEST_LIMIT;
//   - its sentry faces the way to RED, and its teleporter stands a step back
//     toward BLU, the nest itself between the two.
// TF2 removes the nests with every round restart, so the shared tick puts them
// back; the places are worked out once per map.
// TF2 picks a nest by its walking distance to BLU's bomb zone, which a map
// without one does not have. With the forward range wide, every nest counts as
// near the front, so Engineers that teleport in find one too. A nest within
// AOT_NEST_FROM_ORIGIN of the map's middle is left out: with no bomb, TF2
// takes the middle as the bomb's place and skips nests that close to it.
// Included from aot.sp.

#define AOT_NEST_NAME "aot_nest_%d"
#define AOT_NEST_LIMIT 8
#define AOT_NEST_SPACING 700.0
#define AOT_NEST_FROM_RED 1200.0
#define AOT_NEST_FROM_BLU 900.0
#define AOT_NEST_FROM_ORIGIN 1350.0
// How far off the shortest way a nest may be: this share longer, plus a bit.
#define AOT_NEST_DETOUR 1.35
#define AOT_NEST_DETOUR_ADD 300.0
// A nest area must be this wide, and its teleporter this far from the sentry.
#define AOT_NEST_WIDTH 64.0
#define AOT_NEST_TELE_MIN 128.0
#define AOT_NEST_TELE_MAX 420.0
#define AOT_NEST_FORWARD_RANGE 100000.0
// Seconds to wait for both teams' spawns before a map gets no nest.
#define AOT_NEST_TRIES 30

// A planned nest: sentry x y z yaw, teleporter x y z.
enum
{
    AotNest_SentryX,
    AotNest_SentryY,
    AotNest_SentryZ,
    AotNest_Yaw,
    AotNest_TeleX,
    AotNest_TeleY,
    AotNest_TeleZ,
    AotNest_Block
};

ArrayList g_AotNests;
char g_AotNestMap[PLATFORM_MAX_PATH];
// The map planned for, and how often: no spawn of a team yet is tried again.
char g_AotNestTryMap[PLATFORM_MAX_PATH];
int g_AotNestTries;
// The first nest made this round; gone means a round restart removed them.
int g_AotNestEntity = INVALID_ENT_REFERENCE;
bool g_AotNestRangeSet;
float g_NextAotNestAt;
ConVar g_CvarAotNestForward;

void InitAotEngineerNests()
{
    g_CvarAotNestForward = FindConVar("tf_bot_engineer_mvm_sentry_hint_bomb_forward_range");
}

// Once a second from the shared tick.
void TickAotEngineerNests()
{
    if (!AotDue(g_NextAotNestAt, 1.0))
    {
        return;
    }
    bool wanted = AreAotMapRulesWanted();
    SetAotNestRange(wanted);
    if (!wanted || EntRefToEntIndex(g_AotNestEntity) != INVALID_ENT_REFERENCE)
    {
        return;
    }
    // The places are worked out again when the map loads the other way round.
    char key[PLATFORM_MAX_PATH];
    FormatEx(key, sizeof(key), "%s/%d", g_AotMap, GetAotRobotTeam());
    if (!StrEqual(g_AotNestMap, key))
    {
        if (!StrEqual(g_AotNestTryMap, key))
        {
            strcopy(g_AotNestTryMap, sizeof(g_AotNestTryMap), key);
            g_AotNestTries = 0;
        }
        delete g_AotNests;
        g_AotNests = new ArrayList(AotNest_Block);
        // A map whose rooms change with each round (pl_goldrush) gives its
        // teams their spawns only once the round starts: try again a while.
        bool last = ++g_AotNestTries >= AOT_NEST_TRIES;
        if (PlanAotEngineerNests(g_AotNests, last) || last)
        {
            strcopy(g_AotNestMap, sizeof(g_AotNestMap), key);
        }
    }
    if (g_AotNests.Length > 0 && FindEntityByClassname(-1, "bot_hint_engineer_nest") == -1)
    {
        MakeAotEngineerNests(g_AotNests);
    }
}

// The map ends or the plugin unloads: TF2's own range comes back.
void SetAotNestRange(bool wide)
{
    if (g_CvarAotNestForward == null || wide == g_AotNestRangeSet)
    {
        return;
    }
    g_AotNestRangeSet = wide;
    if (wide)
    {
        g_CvarAotNestForward.SetFloat(AOT_NEST_FORWARD_RANGE);
    }
    else
    {
        g_CvarAotNestForward.RestoreDefault();
    }
}

// ---- Making the entities ----------------------------------------------------------

void MakeAotEngineerNests(ArrayList nests)
{
    float nest[AotNest_Block];
    int made;
    for (int index = 0; index < nests.Length; index++)
    {
        nests.GetArray(index, nest, AotNest_Block);
        char name[32];
        FormatEx(name, sizeof(name), AOT_NEST_NAME, index);
        float sentry[3];
        float tele[3];
        float middle[3];
        for (int axis = 0; axis < 3; axis++)
        {
            sentry[axis] = nest[AotNest_SentryX + axis];
            tele[axis] = nest[AotNest_TeleX + axis];
            middle[axis] = (sentry[axis] + tele[axis]) * 0.5;
        }
        // The sentry and teleporter hints first: a nest looks for its
        // hints by name a moment after it spawns.
        MakeAotNestHint("bot_hint_sentrygun", name, sentry, nest[AotNest_Yaw]);
        MakeAotNestHint("bot_hint_teleporter_exit", name, tele, nest[AotNest_Yaw]);
        int entity = MakeAotNestHint("bot_hint_engineer_nest", name, middle, nest[AotNest_Yaw]);
        if (entity != -1 && made++ == 0)
        {
            g_AotNestEntity = EntIndexToEntRef(entity);
        }
    }
    if (made == 0)
    {
        // Never again this map: the hints would pile up once a second.
        LogError("AOT could not make the robot Engineers' nests on %s", g_AotMap);
        nests.Clear();
    }
    AotTrace("aot_engineer_nests", "made=%d", made);
}

int MakeAotNestHint(const char[] classname, const char[] name, const float origin[3], float yaw)
{
    int entity = CreateEntityByName(classname);
    if (entity == -1)
    {
        return -1;
    }
    DispatchKeyValue(entity, "targetname", name);
    DispatchKeyValue(entity, "StartDisabled", "0");
    char team[4];
    IntToString(GetAotRobotTeam(), team, sizeof(team));
    DispatchKeyValue(entity, "TeamNum", team);
    float angles[3];
    angles[1] = yaw;
    DispatchKeyValueVector(entity, "origin", origin);
    DispatchKeyValueVector(entity, "angles", angles);
    if (!DispatchSpawn(entity))
    {
        AcceptEntityInput(entity, "Kill");
        return -1;
    }
    return entity;
}

// ---- Planning ----------------------------------------------------------------------

// False when a team has no spawn on the mesh yet; logged only when last.
bool PlanAotEngineerNests(ArrayList nests, bool last)
{
    ArrayList areas = null;
    ArrayList links = null;
    char reason[128];
    if (!LoadNavFileAreas(g_AotMap, areas, links, reason, sizeof(reason)))
    {
        LogMessage("AOT: no places for robot Engineers to build on %s (%s)", g_AotMap, reason);
        return true;
    }
    // "BLU" is the robots' side and "RED" the humans', swapped when the robots
    // play RED.
    ArrayList fromBlu = MeasureAotNavFromSpawns(areas, links, view_as<TFTeam>(GetAotRobotTeam()));
    // From each area on to RED's spawns: the robots' way goes there.
    ArrayList fromRed = MeasureAotNavFromSpawns(areas, links, view_as<TFTeam>(GetAotTargetTeam()), true);
    bool found = fromBlu != null && fromRed != null;
    if (found)
    {
        PickAotNestAreas(nests, areas, links, fromBlu, fromRed);
        LogMessage("AOT: %d places for robot Engineers to build on %s", nests.Length, g_AotMap);
    }
    else if (last)
    {
        LogMessage("AOT: no places for robot Engineers to build on %s (no spawn of %s on the mesh)", g_AotMap, (fromBlu == null) != IsAotRobotsRed() ? "BLU" : "RED");
    }
    delete fromBlu;
    delete fromRed;
    delete areas;
    delete links;
    return found;
}

void PickAotNestAreas(ArrayList nests, ArrayList areas, ArrayList links, ArrayList fromBlu, ArrayList fromRed)
{
    float shortest = AOT_NAV_UNREACHED;
    for (int area = 0; area < areas.Length; area++)
    {
        float way = view_as<float>(fromBlu.Get(area)) + view_as<float>(fromRed.Get(area));
        shortest = way < shortest ? way : shortest;
    }
    if (shortest >= AOT_NAV_UNREACHED)
    {
        return;
    }
    // Candidates sorted by how far off the shortest way they are.
    ArrayList candidates = new ArrayList(2);
    float candidate[2];
    for (int area = 0; area < areas.Length; area++)
    {
        float blu = fromBlu.Get(area);
        float red = fromRed.Get(area);
        if (red < AOT_NEST_FROM_RED || blu < AOT_NEST_FROM_BLU || blu + red > shortest * AOT_NEST_DETOUR + AOT_NEST_DETOUR_ADD)
        {
            continue;
        }
        candidate[0] = blu + red;
        candidate[1] = view_as<float>(area);
        candidates.PushArray(candidate, 2);
    }
    candidates.SortCustom(SortAotNestCandidates);
    float nest[AotNest_Block];
    for (int index = 0; index < candidates.Length && nests.Length < AOT_NEST_LIMIT; index++)
    {
        int area = view_as<int>(candidates.Get(index, 1));
        if (PlanAotNestAt(areas, links, fromBlu, fromRed, area, nest) && !IsAotNestNear(nests, nest))
        {
            nests.PushArray(nest, AotNest_Block);
        }
    }
    delete candidates;
}

// A nest with its sentry on this area. False when the area cannot hold one.
bool PlanAotNestAt(ArrayList areas, ArrayList links, ArrayList fromBlu, ArrayList fromRed, int area, float nest[AotNest_Block])
{
    if ((areas.Get(area, NavArea_Flags) & AOT_EXIT_NAV_AVOID) || GetNavFileWidth(areas, area) < AOT_NEST_WIDTH)
    {
        return false;
    }
    float sentry[3];
    GetNavFileCenter(areas, area, sentry);
    if (GetVectorLength(sentry) < AOT_NEST_FROM_ORIGIN || !IsAotNestSpotFree(sentry))
    {
        return false;
    }
    // The teleporter: a few steps back toward BLU.
    int back = area;
    float tele[3];
    bool found;
    for (int step = 0; step < 4 && !found; step++)
    {
        back = NextAotNavStep(areas, links, fromBlu, back);
        if (back == -1)
        {
            return false;
        }
        GetNavFileCenter(areas, back, tele);
        float apart = GetVectorDistance(sentry, tele);
        if (apart > AOT_NEST_TELE_MAX)
        {
            return false;
        }
        // Robots leaving the teleporter must have a way on to RED too.
        found = apart >= AOT_NEST_TELE_MIN && view_as<float>(fromRed.Get(back)) < AOT_NAV_UNREACHED
            && !(areas.Get(back, NavArea_Flags) & AOT_EXIT_NAV_AVOID) && IsAotNestSpotFree(tele);
    }
    if (!found)
    {
        return false;
    }
    // The sentry faces a few steps along the way to RED.
    int ahead = area;
    for (int step = 0; step < 6; step++)
    {
        int next = NextAotNavStep(areas, links, fromRed, ahead);
        if (next == -1)
        {
            break;
        }
        ahead = next;
    }
    float facing[3];
    GetNavFileCenter(areas, ahead, facing);
    if (ahead == area)
    {
        MakeVectorFromPoints(tele, sentry, facing);
        AddVectors(sentry, facing, facing);
    }
    for (int axis = 0; axis < 3; axis++)
    {
        nest[AotNest_SentryX + axis] = sentry[axis];
        nest[AotNest_TeleX + axis] = tele[axis];
    }
    nest[AotNest_Yaw] = RadToDeg(ArcTangent2(facing[1] - sentry[1], facing[0] - sentry[0]));
    return true;
}

// The linked area with the smallest distance in this list, when it is smaller
// than this area's; else -1.
int NextAotNavStep(ArrayList areas, ArrayList links, ArrayList distances, int area)
{
    float best = distances.Get(area);
    int next = -1;
    int first = areas.Get(area, NavArea_Link);
    int last = first + areas.Get(area, NavArea_Links);
    for (int link = first; link < last; link++)
    {
        int other = links.Get(link, 0);
        if (other != -1 && view_as<float>(distances.Get(other)) < best)
        {
            best = distances.Get(other);
            next = other;
        }
    }
    return next;
}

// Room for a sentry: no wall or ceiling, and not in a spawn room.
bool IsAotNestSpotFree(const float point[3])
{
    float start[3];
    start[0] = point[0];
    start[1] = point[1];
    start[2] = point[2] + 8.0;
    if (IsAotInRespawnRoom(start))
    {
        return false;
    }
    float mins[3] = {-28.0, -28.0, 0.0};
    float maxs[3] = {28.0, 28.0, 72.0};
    TR_TraceHullFilter(start, start, mins, maxs, MASK_PLAYERSOLID_BRUSHONLY, TraceAotNestWorld);
    return !TR_DidHit();
}

public bool TraceAotNestWorld(int entity, int contentsMask)
{
    return entity == 0;
}

bool IsAotNestNear(ArrayList nests, const float nest[AotNest_Block])
{
    float other[AotNest_Block];
    for (int index = 0; index < nests.Length; index++)
    {
        nests.GetArray(index, other, AotNest_Block);
        float dx = other[AotNest_SentryX] - nest[AotNest_SentryX];
        float dy = other[AotNest_SentryY] - nest[AotNest_SentryY];
        float dz = other[AotNest_SentryZ] - nest[AotNest_SentryZ];
        if (dx * dx + dy * dy + dz * dz < AOT_NEST_SPACING * AOT_NEST_SPACING)
        {
            return true;
        }
    }
    return false;
}

public int SortAotNestCandidates(int index1, int index2, Handle array, Handle hndl)
{
    ArrayList list = view_as<ArrayList>(array);
    float first = list.Get(index1, 0);
    float second = list.Get(index2, 0);
    return first < second ? -1 : (first > second ? 1 : 0);
}
