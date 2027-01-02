// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_CORE_INCLUDED
    #endinput
#endif
#define _AOT_CORE_INCLUDED

// AOT: the plugin's state, settings and the small helpers every module uses
// (config files, entity lookups, the shared tick, test traces).
// Included from aot.sp.

// The shared tick. Every module runs on it at its own pace (AotDue).
#define AOT_TICK 0.5

ConVar g_CvarAotEnabled;
ConVar g_CvarAotPopfile;
ConVar g_CvarAotDefaultMission;
ConVar g_CvarAotMarkerInterval;

GlobalForward g_AotPlanForward;
GlobalForward g_AotLoadedForward;
GlobalForward g_AotMapEditForward;
GlobalForward g_AotMarkerForward;
GlobalForward g_AotTraceForward;

// The current map, lower case, without a Workshop prefix.
char g_AotMap[PLATFORM_MAX_PATH];
// The same map by the name the engine loads (a Workshop map's
// "workshop/<name>.ugc<id>", in its own upper and lower case): for its files.
char g_AotMapFile[PLATFORM_MAX_PATH];
// The map loaded as AOT: it was turned into Mann vs. Machine at OnMapInit and
// has a mission (g_AotPopfile).
bool g_AotPlanned;
// This map loaded with its teams swapped (map_swap.inc): the robots play RED.
bool g_AotMapSwapped;
// This map loaded for humans attacking as BLU (blu_attack.inc): the map keeps
// its teams and the robots play RED, defending RED's base.
bool g_AotBluAttack;
// This map loaded with robot spawn points in both bases, so the humans can
// switch between defending as RED and attacking as BLU without loading it
// again (side_live.inc).
bool g_AotBothSides;
// The mission was loaded (tf_mvm_popfile) and AOT looks after the map.
bool g_AotRuntime;
char g_AotPopfile[AOT_MAX_MISSION];
// The spawn point names the mission sends robots to (spawn_names.inc).
StringMap g_AotSpawnNames;

// ---- Maps ---------------------------------------------------------------------

// A map's own name, lower case. A Workshop map runs under the name
// "workshop/<name>.ugc<id>"; AOT's configs list it as <name>.
void NormalizeAotMapName(const char[] raw, char[] map, int maxlen)
{
    if (!GetMapDisplayName(raw, map, maxlen))
    {
        strcopy(map, maxlen, raw);
    }
    LowerAotString(map);
}

void LowerAotString(char[] text)
{
    for (int index = 0; text[index] != '\0'; index++)
    {
        text[index] = CharToLower(text[index]);
    }
}

// A Mann vs. Machine map of its own. The map being played is read from its
// entities (map_mode.inc); any other map, whose entities AOT cannot see, goes
// by its mvm_ name, as TF2's own map lists do.
bool IsAotMvmMapName(const char[] map)
{
    if (g_AotMap[0] != '\0' && StrEqual(map, g_AotMap, false) && IsAotMapModeKnown())
    {
        return IsAotMvmMap();
    }
    return StrContains(map, "mvm_", false) == 0;
}

// Maps nobody plays a match on: the menu background, the item test room and
// the single-player training maps. They never get the default mission.
bool IsAotUnplayableMapName(const char[] map)
{
    return StrContains(map, "background", false) == 0 || StrEqual(map, "itemtest", false) || StrContains(map, "tr_", false) == 0;
}

// ---- Entities -----------------------------------------------------------------

// An entity without a networked slot has no index: SourceMod hands out its
// reference (negative) in place of one. TF2 makes a few classes that way, and
// Rafmod (sigsegv-mvm) makes many more so to save slots: path_track,
// game_round_win, point_populator_interface, the Engineer hints. So any entity
// is kept through AotEntRef, and "> MaxClients" is never asked of one.
int AotEntRef(int entity)
{
    return entity < 0 ? entity : EntIndexToEntRef(entity);
}

// A valid entity that is neither a player nor the world.
bool IsAotThing(int entity)
{
    return entity != -1 && (entity < 0 || entity > MaxClients) && IsValidEntity(entity);
}

// A cart, for FindEntityByClassname: a map's script may add to the class of its
// cart (pl_citadel makes it func_tracktrain_advanced).
#define AOT_CART_CLASS "func_tracktrain*"

// The next entity after start with this targetname, or -1.
int FindAotEntityByName(const char[] name, const char[] classname = "*", int start = -1)
{
    char target[128];
    int entity = start;
    while ((entity = FindEntityByClassname(entity, classname)) != -1)
    {
        if (!HasEntProp(entity, Prop_Data, "m_iName"))
        {
            continue;
        }
        GetEntPropString(entity, Prop_Data, "m_iName", target, sizeof(target));
        if (StrEqual(target, name))
        {
            return entity;
        }
    }
    return -1;
}

int CountAotEntitiesNamed(const char[] name, const char[] classname)
{
    int count;
    int entity = -1;
    while ((entity = FindAotEntityByName(name, classname, entity)) != -1)
    {
        count++;
    }
    return count;
}

// The map's entity of this class, made when the map has none. -1 on failure.
int FindOrCreateAotEntity(const char[] classname)
{
    int entity = FindEntityByClassname(-1, classname);
    if (entity == -1)
    {
        entity = CreateEntityByName(classname);
        if (entity == -1 || !DispatchSpawn(entity))
        {
            if (entity != -1 && IsValidEntity(entity))
            {
                AcceptEntityInput(entity, "Kill");
            }
            return -1;
        }
        ActivateEntity(entity);
    }
    return IsValidEntity(entity) ? entity : -1;
}

public Action Timer_AotRemoveEntity(Handle timer, any ref)
{
    int entity = EntRefToEntIndex(ref);
    if (entity != INVALID_ENT_REFERENCE && IsValidEntity(entity))
    {
        RemoveEntity(entity);
    }
    return Plugin_Stop;
}

// A robot: a mission bot (not a test's human stand-in) on the robots' team
// (BLU, or RED when reversed: robot_team.inc), alive.
bool IsAotRobot(int client)
{
    return IsAotMissionBot(client) && GetClientTeam(client) == GetAotRobotTeam() && IsPlayerAlive(client);
}

// The wave being played, from the objective resource; 0 when unknown.
int GetAotWave()
{
    int objective = FindEntityByClassname(-1, "tf_objective_resource");
    if (objective == -1 || !HasEntProp(objective, Prop_Send, "m_nMannVsMachineWaveCount"))
    {
        return 0;
    }
    return GetEntProp(objective, Prop_Send, "m_nMannVsMachineWaveCount");
}

// ---- The shared tick ------------------------------------------------------------

// True once every interval seconds, kept in nextAt. Game time starts again
// with every map, so a time left from the last map counts as due.
bool AotDue(float &nextAt, float interval)
{
    float now = GetGameTime();
    if (now < nextAt && nextAt - now <= interval)
    {
        return false;
    }
    nextAt = now + interval;
    return true;
}

// ---- Test traces ----------------------------------------------------------------

// One line per moment a test checks, for a plugin that listens to
// AOT_OnTrace (a test plugin). Nothing happens without one.
void AotTrace(const char[] kind, const char[] format = "", any ...)
{
    if (g_AotTraceForward == null || g_AotTraceForward.FunctionCount == 0)
    {
        return;
    }
    char detail[256];
    VFormat(detail, sizeof(detail), format, 3);
    PrintToServer("[AOT TRACE] %s %s", kind, detail);
    Call_StartForward(g_AotTraceForward);
    Call_PushString(kind);
    Call_PushString(detail);
    Call_Finish();
}
