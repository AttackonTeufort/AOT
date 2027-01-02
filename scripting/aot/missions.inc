// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MISSIONS_INCLUDED
    #endinput
#endif
#define _AOT_MISSIONS_INCLUDED

// AOT: which mission a map runs, and loading it.
// Included from aot.sp.
//
// A map's mission comes from, in this order: the aot_popfile override, the
// first mission of the map's file (configs/aot/maps/<map>.ini, map_file.inc)
// when the owner fixed it, a mission another plugin plans for the map
// (AOT_OnPlanMission), or aot_default_mission. That is "random" unless the
// owner sets it: each load then picks a mission the map can run, from its
// file's list and the catalogue, never the one it ran last when there is
// another (PickAotRandomMission). A map's file mission is fixed when
// aot_default_mission is not "random", or when the file says "fixed = yes".
// It is chosen while the map loads, so its spawn points come with the map,
// and loaded once the configs have run.

// The mission a map runs when aot_default_mission is "random" but finds no
// complete mission for it, so any TF2 map, stock or not, is AOT without a
// map file. The robots come from where
// BLU spawns (spawns.inc), and the mission is adapted to the map when it
// loads (no Tank waves off payload maps). An intermediate mission, light
// enough for small arena maps.
#define AOT_DEFAULT_MISSION "int_big_apple_barricade"

// The aot_default_mission for a map; false when it is off or the map is not
// one people play a match on.
bool GetAotDefaultMission(const char[] mapName, char[] popfile, int maxlen)
{
    popfile[0] = '\0';
    if (g_CvarAotDefaultMission == null || IsAotUnplayableMapName(mapName))
    {
        return false;
    }
    g_CvarAotDefaultMission.GetString(popfile, maxlen);
    TrimString(popfile);
    if (!AOT_IsSafePopfile(popfile))
    {
        popfile[0] = '\0';
        return false;
    }
    return true;
}

// The mission the aot_popfile override names for every map.
bool FindAotPopfileOverride(char[] popfile, int maxlen)
{
    popfile[0] = '\0';
    if (g_CvarAotPopfile != null)
    {
        g_CvarAotPopfile.GetString(popfile, maxlen);
        TrimString(popfile);
        if (!StrEqual(popfile, "auto", false) && AOT_IsSafePopfile(popfile))
        {
            return true;
        }
    }
    popfile[0] = '\0';
    return false;
}

// The mission the aot_popfile override or the map's file names for a map.
bool FindAotListedMission(const char[] mapName, char[] popfile, int maxlen)
{
    return FindAotPopfileOverride(popfile, maxlen) || GetAotMapStartMission(mapName, popfile, maxlen);
}

// Whether a map starts with the first mission of its file instead of a random
// one: aot_default_mission is not "random" (the owner set one mission, or
// none), the file says "fixed = yes", or the map is one aot_default_mission
// skips (IsAotUnplayableMapName), which only its file makes AOT.
bool IsAotMapMissionFixed(const char[] mapName)
{
    char setting[AOT_MAX_MISSION];
    if (g_CvarAotDefaultMission != null)
    {
        g_CvarAotDefaultMission.GetString(setting, sizeof(setting));
        TrimString(setting);
    }
    return !StrEqual(setting, AOT_RANDOM_MISSION, false) || IsAotUnplayableMapName(mapName) || IsAotMapFileFixed(mapName);
}

// The mission a map must run: the aot_popfile override, or its file's first
// when that is fixed. False when the map's mission is picked at random.
bool FindAotFixedMission(const char[] mapName, char[] popfile, int maxlen)
{
    if (FindAotPopfileOverride(popfile, maxlen))
    {
        return true;
    }
    return IsAotMapMissionFixed(mapName) && GetAotMapStartMission(mapName, popfile, maxlen);
}

// Whether a map would run as AOT with the current settings (AOT_IsAotMap).
bool IsAotMapName(const char[] mapName)
{
    char popfile[AOT_MAX_MISSION];
    return g_CvarAotEnabled.BoolValue && !IsAotMvmMapName(mapName) && (FindAotListedMission(mapName, popfile, sizeof(popfile)) || GetAotDefaultMission(mapName, popfile, sizeof(popfile)));
}

// The mission another plugin plans for a loading map, if any.
bool AskAotPlannedMission(const char[] mapName, char[] popfile, int maxlen)
{
    popfile[0] = '\0';
    Action result = Plugin_Continue;
    Call_StartForward(g_AotPlanForward);
    Call_PushString(mapName);
    Call_PushStringEx(popfile, maxlen, SM_PARAM_STRING_UTF8 | SM_PARAM_STRING_COPY, SM_PARAM_COPYBACK);
    Call_PushCell(maxlen);
    if (Call_Finish(result) != SP_ERROR_NONE || result != Plugin_Changed)
    {
        popfile[0] = '\0';
        return false;
    }
    TrimString(popfile);
    return AOT_IsSafePopfile(popfile);
}

// Two missions can be meant for a loading map: the fixed one and the one a
// plugin plans to switch to. Both get their spawn points, since TF2 refuses
// a mission whose spawn points are not part of the map ("Invalid Where
// argument"). The map runs the fixed mission, or the planned one when it
// has none, or the one it ran before a switch of side loaded it again
// (map_swap.inc), or aot_default_mission when it has none of them
// (g_AotPopfile): a
// planned mission wins over a random pick, so a plugin such as a match
// maker gets the mission it asks for.
// loadName is the file of the mission the map runs, plannedLoad the file of
// the other one or "". False when the map has no complete mission.
// g_AotRandomPick: the map's mission is a random pick of aot_default_mission.
bool g_AotRandomPick;

bool PlanAotMission(const char[] mapName, char[] loadName, char[] plannedLoad, int maxlen)
{
    g_AotRandomPick = false;
    char kept[AOT_MAX_MISSION];
    bool keeps = TakeAotKeptMission(mapName, kept, sizeof(kept));
    char listedMission[AOT_MAX_MISSION];
    bool listed = FindAotFixedMission(mapName, listedMission, sizeof(listedMission));
    if (listed)
    {
        AOT_GetPopfileLoadName(mapName, listedMission, loadName, maxlen);
        listed = AOT_ArePopfileBasesPresent(loadName);
    }
    char planned[AOT_MAX_MISSION];
    plannedLoad[0] = '\0';
    if (AskAotPlannedMission(mapName, planned, sizeof(planned)) && !StrEqual(planned, listedMission, false))
    {
        AOT_GetPopfileLoadName(mapName, planned, plannedLoad, maxlen);
        if (!AOT_ArePopfileBasesPresent(plannedLoad))
        {
            plannedLoad[0] = '\0';
        }
    }
    if (listed)
    {
        strcopy(g_AotPopfile, sizeof(g_AotPopfile), listedMission);
        return true;
    }
    if (plannedLoad[0] == '\0')
    {
        if (keeps)
        {
            AOT_GetPopfileLoadName(mapName, kept, loadName, maxlen);
            if (AOT_ArePopfileBasesPresent(loadName))
            {
                strcopy(g_AotPopfile, sizeof(g_AotPopfile), kept);
                LogMessage("AOT: %s keeps its mission %s after the switch of side", mapName, kept);
                return true;
            }
        }
        return PlanAotDefaultMission(mapName, loadName, maxlen);
    }
    strcopy(g_AotPopfile, sizeof(g_AotPopfile), planned);
    strcopy(loadName, maxlen, plannedLoad);
    plannedLoad[0] = '\0';
    return true;
}

// The map runs aot_default_mission, when that is on and its file is complete.
// "random" picks a mission the map can run (mission_catalog.inc) each time
// the map loads; with none complete it runs AOT_DEFAULT_MISSION.
bool PlanAotDefaultMission(const char[] mapName, char[] loadName, int maxlen)
{
    char mission[AOT_MAX_MISSION];
    if (!GetAotDefaultMission(mapName, mission, sizeof(mission)))
    {
        return false;
    }
    char setting[AOT_MAX_MISSION];
    strcopy(setting, sizeof(setting), mission);
    if (StrEqual(mission, AOT_RANDOM_MISSION, false) && !PickAotRandomMission(mapName, mission, sizeof(mission)))
    {
        LogError("AOT: %s runs %s: neither its map file nor the mission catalogue %s has a complete mission of a normal, intermediate or advanced tier for it", mapName, AOT_DEFAULT_MISSION, AOT_MISSION_CATALOG);
        strcopy(mission, sizeof(mission), AOT_DEFAULT_MISSION);
    }
    AOT_GetPopfileLoadName(mapName, mission, loadName, maxlen);
    if (!AOT_ArePopfileBasesPresent(loadName))
    {
        LogError("AOT: %s does not run the default mission %s: its population file is incomplete", mapName, mission);
        return false;
    }
    strcopy(g_AotPopfile, sizeof(g_AotPopfile), mission);
    g_AotRandomPick = StrEqual(setting, AOT_RANDOM_MISSION, false);
    return true;
}

int EnsureAotGameRules()
{
    int gameRules = FindOrCreateAotEntity("tf_gamerules");
    if (gameRules == -1)
    {
        return -1;
    }
    // The game rules are not inside the tf_gamerules entity: that entity only
    // points at them. SetEntProp on it writes at the rule's offset from the
    // entity instead, into whatever memory lies behind that small entity. On
    // Badlands the two bytes landed in the nav mesh and the server crashed on
    // the first round restart (the self-test: "the server stopped", an access
    // violation in CTFNavMesh::ComputeInvasionAreas); on other maps they hit
    // something else unseen. GameRules_SetProp writes to the rules themselves.
    // The map is already Mann vs. Machine when its logic entity came with the
    // map (AppendAotLogic), so this only runs when that did not happen.
    if (GameRules_GetProp("m_bPlayingMannVsMachine") == 0)
    {
        GameRules_SetProp("m_bPlayingMannVsMachine", 1);
        GameRules_SetProp("m_nGameType", 5);
    }
    return gameRules;
}

int EnsureAotLogic()
{
    int logic = FindOrCreateAotEntity("tf_logic_mann_vs_machine");
    if (logic != -1)
    {
        AcceptEntityInput(logic, "Enable");
    }
    return logic;
}

// Once the configs have run: the map loads the mission chosen for it, or the
// one the aot_popfile override or the map's fixed file mission names now.
void StartAotMission()
{
    if (!g_AotPlanned || g_AotRuntime)
    {
        return;
    }
    char mission[AOT_MAX_MISSION];
    if (!FindAotFixedMission(g_AotMap, mission, sizeof(mission)))
    {
        strcopy(mission, sizeof(mission), g_AotPopfile);
        // aot.cfg ran after this map, the first since the server started,
        // was planned with the plugin's default: a mission it names wins.
        char setting[AOT_MAX_MISSION];
        char loadName[AOT_MAX_MISSION];
        if (g_AotRandomPick && GetAotDefaultMission(g_AotMap, setting, sizeof(setting)) && !StrEqual(setting, AOT_RANDOM_MISSION, false))
        {
            AOT_GetPopfileLoadName(g_AotMap, setting, loadName, sizeof(loadName));
            if (AOT_IsSafePopfile(setting) && AOT_ArePopfileBasesPresent(loadName))
            {
                strcopy(mission, sizeof(mission), setting);
            }
        }
    }
    if (!LoadAotMission(mission))
    {
        // The map stays without waves instead of crashing on round start.
        g_AotPlanned = false;
        g_AotPopfile[0] = '\0';
    }
}

// Loads a mission on this AOT map: at map start and for AOT_LoadMission.
// False when the mission is unsafe or incomplete; the running one stays.
bool LoadAotMission(const char[] mission)
{
    if (!g_AotPlanned || !AOT_IsSafePopfile(mission))
    {
        return false;
    }
    char loadName[AOT_MAX_MISSION];
    AOT_GetPopfileLoadName(g_AotMap, mission, loadName, sizeof(loadName));
    // A missing #base file crashes the server on the next round start.
    if (!AOT_ArePopfileBasesPresent(loadName))
    {
        LogError("AOT: %s does not load mission %s: its population file is incomplete", g_AotMap, mission);
        return false;
    }
    if (!g_AotRuntime && (EnsureAotGameRules() == -1 || EnsureAotLogic() == -1))
    {
        LogError("AOT could not create the MvM rules bridge on %s", g_AotMap);
        return false;
    }
    // TF2 looks the spawn points up while it reads the mission.
    EnsureAotSpawnNames(loadName);
    RememberAotSpawnNames(loadName);
    // Off payload maps, the mission's Tanks are giants before TF2 reads it.
    AdaptAotMissionTanks(mission, loadName, sizeof(loadName));
    g_AotRuntime = true;
    strcopy(g_AotPopfile, sizeof(g_AotPopfile), mission);
    ForgetAotTankMission();
    RememberAotLastMission(g_AotMap, mission);
    AskAotPopfile(loadName);
    LogMessage("AOT: %s runs mission %s (file %s.pop)", g_AotMap, mission, loadName);
    Call_StartForward(g_AotLoadedForward);
    Call_PushString(g_AotMap);
    Call_PushString(mission);
    Call_Finish();
    return true;
}

// ---- did TF2 take the mission? -----------------------------------------------------

// Rafmod refuses every tf_mvm_popfile in the first ten seconds of a fresh
// server ("Could not find a valid population file"), and the map then had no
// robots. So AOT looks what TF2 runs, and asks again until it is the mission.
// An empty server sleeps: timers go on, but the game clock stands still and
// those ten seconds never end. Looks count only while that clock runs, so a
// server that fell asleep on the map loads the mission when somebody joins.
#define AOT_POPFILE_LOOK 2.0
#define AOT_POPFILE_LOOKS 10

char g_AotAskedPopfile[AOT_MAX_MISSION];
// The mission that file is of, as the map's file names it.
char g_AotAskedMission[AOT_MAX_MISSION];
Handle g_AotPopfileTimer;
int g_AotPopfileLooks;
float g_AotPopfileLookTime;

void InitAotPopfileCheck()
{
    AddCommandListener(OnAotPopfileCommand, "tf_mvm_popfile");
}

void AskAotPopfile(const char[] loadName)
{
    strcopy(g_AotAskedPopfile, sizeof(g_AotAskedPopfile), loadName);
    strcopy(g_AotAskedMission, sizeof(g_AotAskedMission), g_AotPopfile);
    StartAotPopfileCheck();
    ServerCommand("tf_mvm_popfile \"%s\"", loadName);
}

void StartAotPopfileCheck()
{
    g_AotPopfileLooks = 0;
    g_AotPopfileLookTime = GetGameTime();
    delete g_AotPopfileTimer;
    g_AotPopfileTimer = CreateTimer(AOT_POPFILE_LOOK, Timer_AotPopfileCheck, _, TIMER_REPEAT);
}

void ForgetAotPopfileCheck()
{
    delete g_AotPopfileTimer;
}

// Somebody else picks a mission meanwhile: theirs stays. Only the server
// console counts: a player's tf_mvm_popfile is TF2's to refuse, not a reason
// for AOT to stop asking for its mission.
public Action OnAotPopfileCommand(int client, const char[] command, int args)
{
    if (client != 0)
    {
        return Plugin_Continue;
    }
    char asked[AOT_MAX_MISSION];
    GetCmdArg(1, asked, sizeof(asked));
    char path[PLATFORM_MAX_PATH];
    FormatEx(path, sizeof(path), "scripts/population/%s.pop", asked);
    // A file loaded again can have changed since AOT read its Tanks (tank.inc).
    // Not for a file TF2 does not find: no round restarts then, and a Tank can
    // be out. Nor while AOT still asks: LoadAotMission did it.
    if (args > 0 && g_AotRuntime && g_AotPopfileTimer == null && FileExists(path, true, NULL_STRING))
    {
        ForgetAotTankMission();
    }
    if (args > 0 && !StrEqual(asked, g_AotAskedPopfile, false))
    {
        AddAotSpawnNames(asked);
        delete g_AotPopfileTimer;
        // Theirs is the map's mission from now on, as AOT_GetMission and the
        // mission menu tell it, when TF2 finds its file.
        if (g_AotRuntime && AOT_IsSafePopfile(asked) && FileExists(path, true, NULL_STRING))
        {
            strcopy(g_AotPopfile, sizeof(g_AotPopfile), asked);
        }
    }
    else if (args > 0 && g_AotRuntime && g_AotPopfileTimer == null && !StrEqual(g_AotPopfile, g_AotAskedMission))
    {
        // AOT's own mission again, after another one: back on the console, or
        // one AOT asked for just before this one came in between.
        strcopy(g_AotPopfile, sizeof(g_AotPopfile), g_AotAskedMission);
        StartAotPopfileCheck();
    }
    return Plugin_Continue;
}

public Action Timer_AotPopfileCheck(Handle timer)
{
    bool loaded = IsAotPopfileLoaded(g_AotAskedPopfile);
    if (!g_AotPlanned || IsAotWaveRunning() || loaded)
    {
        if (loaded)
        {
            LogMessage("AOT: TF2 has loaded %s.pop on %s", g_AotAskedPopfile, g_AotMap);
        }
        g_AotPopfileTimer = null;
        return Plugin_Stop;
    }
    float now = GetGameTime();
    bool asleep = now - g_AotPopfileLookTime < AOT_POPFILE_LOOK / 2.0;
    g_AotPopfileLookTime = now;
    if (asleep)
    {
        return Plugin_Continue;
    }
    if (++g_AotPopfileLooks > AOT_POPFILE_LOOKS)
    {
        LogError("AOT: TF2 does not load the mission file %s.pop on %s: no robots come", g_AotAskedPopfile, g_AotMap);
        g_AotPopfileTimer = null;
        return Plugin_Stop;
    }
    if (g_AotPopfileLooks == 1)
    {
        LogMessage("AOT: TF2 has not loaded %s.pop on %s yet; AOT asks again", g_AotAskedPopfile, g_AotMap);
    }
    ServerCommand("tf_mvm_popfile \"%s\"", g_AotAskedPopfile);
    return Plugin_Continue;
}

// TF2 keeps the file's path as it found it, with or without its folder.
bool IsAotPopfileLoaded(const char[] loadName)
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (resource == -1)
    {
        return false;
    }
    char running[PLATFORM_MAX_PATH];
    char file[PLATFORM_MAX_PATH];
    GetEntPropString(resource, Prop_Send, "m_iszMvMPopfileName", running, sizeof(running));
    FormatEx(file, sizeof(file), "%s.pop", loadName);
    int at = strlen(running) - strlen(file);
    return at >= 0 && StrEqual(running[at], file, false) && (at == 0 || running[at - 1] == '/' || running[at - 1] == '\\');
}
