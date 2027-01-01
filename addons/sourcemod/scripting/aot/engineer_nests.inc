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
//     toward BLU, the nest itself between the two, where an Engineer has room.
// nest_plan.inc picks the places.
// TF2 removes the nests with every round restart, so the shared tick puts them
// back; the places are worked out once per map, and again for each stage of a
// map the humans attack in stages (attack_stages.inc): its spawns are others.
// TF2 picks a nest by its walking distance to BLU's bomb zone, which a map
// without one does not have. With the forward range wide, every nest counts as
// near the front, so Engineers that teleport in find one too. With no bomb,
// TF2 takes the map's middle as the bomb's place and skips nests close to it,
// which left small maps with none: that distance is 0 while AOT runs.
// Included from aot.sp.

#define AOT_NEST_NAME "aot_nest_%d"
#define AOT_NEST_LIMIT 8
#define AOT_NEST_FORWARD_RANGE 100000.0
// A map with no place for a nest yet is tried again this often, this many
// seconds apart: its teams may have no spawns yet, or the other team's.
#define AOT_NEST_TRIES 15
#define AOT_NEST_AGAIN 3.0

// A planned nest: sentry x y z yaw, teleporter x y z, and where the Engineer
// arrives, x y z.
enum
{
    AotNest_SentryX,
    AotNest_SentryY,
    AotNest_SentryZ,
    AotNest_Yaw,
    AotNest_TeleX,
    AotNest_TeleY,
    AotNest_TeleZ,
    AotNest_StandX,
    AotNest_StandY,
    AotNest_StandZ,
    AotNest_Block
};

ArrayList g_AotNests;
char g_AotNestMap[PLATFORM_MAX_PATH];
// The map planned for, and how often: one with no place yet is tried again.
char g_AotNestTryMap[PLATFORM_MAX_PATH];
int g_AotNestTries;
// The first nest made this round; gone means a round restart removed them.
int g_AotNestEntity = INVALID_ENT_REFERENCE;
bool g_AotNestRangeSet;
float g_NextAotNestAt;
ConVar g_CvarAotNestForward;
ConVar g_CvarAotNestFromBomb;

#include "nest_plan.inc"

void InitAotEngineerNests()
{
    g_CvarAotNestForward = FindConVar("tf_bot_engineer_mvm_sentry_hint_bomb_forward_range");
    g_CvarAotNestFromBomb = FindConVar("tf_bot_engineer_mvm_hint_min_distance_from_bomb");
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
    // A round just started: its stage is not known yet, or the robots' spawn
    // points still stand in the last stage's room (payload_spawns.inc). Places
    // picked from there left stage 2 of cp_dustbowl with one.
    if (IsAotStageReadDue() || IsAotStageSpawnMoveDue())
    {
        return;
    }
    // The places are worked out again when the map loads the other way round,
    // and when another stage is played.
    char key[PLATFORM_MAX_PATH];
    FormatEx(key, sizeof(key), "%s/%d/%d", g_AotMap, GetAotRobotTeam(), GetAotStage());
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
        // teams their spawns only once the round starts, and on
        // plr_hightower RED's rooms are BLU's until then: try again a while.
        bool last = ++g_AotNestTries >= AOT_NEST_TRIES;
        if (PlanAotEngineerNests(g_AotNests, last) || last)
        {
            strcopy(g_AotNestMap, sizeof(g_AotNestMap), key);
        }
        else
        {
            g_NextAotNestAt = GetGameTime() + AOT_NEST_AGAIN;
        }
    }
    if (g_AotNests.Length > 0)
    {
        RemoveAotMapNests();
        MakeAotEngineerNests(g_AotNests);
    }
}

// A map starts: places planned for an earlier load of the same map can be of
// an older mesh, or of the other base (aot_blu_role).
void ForgetAotEngineerNests()
{
    g_AotNestMap[0] = '\0';
    g_AotNestTryMap[0] = '\0';
}

// The map ends or the plugin unloads: TF2's own ranges come back.
void SetAotNestRange(bool wide)
{
    if (g_CvarAotNestForward == null || g_CvarAotNestFromBomb == null || wide == g_AotNestRangeSet)
    {
        return;
    }
    g_AotNestRangeSet = wide;
    if (wide)
    {
        g_CvarAotNestForward.SetFloat(AOT_NEST_FORWARD_RANGE);
        g_CvarAotNestFromBomb.SetFloat(0.0);
    }
    else
    {
        g_CvarAotNestForward.RestoreDefault();
        g_CvarAotNestFromBomb.RestoreDefault();
    }
}

// ---- Making the entities ----------------------------------------------------------

// A normal map can have a few nests of its own that nobody finished:
// pl_breadspace's are for RED only and most have no sentry or teleporter. AOT's
// take their place.
void RemoveAotMapNests()
{
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "bot_hint_engineer_nest")) != -1)
    {
        AcceptEntityInput(entity, "Kill");
    }
}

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
        float stand[3];
        for (int axis = 0; axis < 3; axis++)
        {
            sentry[axis] = nest[AotNest_SentryX + axis];
            tele[axis] = nest[AotNest_TeleX + axis];
            stand[axis] = nest[AotNest_StandX + axis];
        }
        // The sentry and teleporter hints first: a nest looks for its
        // hints by name a moment after it spawns.
        MakeAotNestHint("bot_hint_sentrygun", name, sentry, nest[AotNest_Yaw]);
        MakeAotNestHint("bot_hint_teleporter_exit", name, tele, nest[AotNest_Yaw]);
        int entity = MakeAotNestHint("bot_hint_engineer_nest", name, stand, nest[AotNest_Yaw]);
        if (entity != -1 && made++ == 0)
        {
            g_AotNestEntity = AotEntRef(entity);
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

// False when the map has no place for a nest yet; logged only when last.
bool PlanAotEngineerNests(ArrayList nests, bool last)
{
    ArrayList areas = null;
    ArrayList links = null;
    char reason[128];
    if (!LoadNavFileAreas(g_AotMapFile, areas, links, reason, sizeof(reason)))
    {
        LogMessage("AOT: no places for robot Engineers to build on %s (%s)", g_AotMap, reason);
        return true;
    }
    bool spawns;
    // From the spawns, then from just outside the spawn rooms.
    for (int outside = 0; outside < 2 && nests.Length == 0; outside++)
    {
        // "BLU" is the robots' side and "RED" the humans', swapped when the
        // robots play RED.
        ArrayList fromBlu = MeasureAotNavFromSpawns(areas, links, view_as<TFTeam>(GetAotRobotTeam()), false, outside == 1);
        // From each area on to RED's spawns: the robots' way goes there.
        ArrayList fromRed = MeasureAotNavFromSpawns(areas, links, view_as<TFTeam>(GetAotTargetTeam()), true, outside == 1);
        spawns = spawns || fromBlu != null;
        if (fromBlu != null && (fromRed != null || last))
        {
            PlanAotNests(nests, areas, links, fromBlu, fromRed);
        }
        delete fromBlu;
        delete fromRed;
    }
    if (nests.Length > 0 || (last && spawns))
    {
        LogMessage("AOT: %d places for robot Engineers to build on %s", nests.Length, g_AotMap);
    }
    else if (last)
    {
        LogMessage("AOT: no places for robot Engineers to build on %s (no spawn of %s on the mesh)", g_AotMap, IsAotRobotsRed() ? "RED" : "BLU");
    }
    delete areas;
    delete links;
    return nests.Length > 0;
}
