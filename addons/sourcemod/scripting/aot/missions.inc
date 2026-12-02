#if defined _AOT_MISSIONS_INCLUDED
    #endinput
#endif
#define _AOT_MISSIONS_INCLUDED

// AOT: which mission a map runs, and loading it.
// Included from aot.sp.
//
// A map's mission comes from, in this order: the aot_popfile override, the
// map list configs/aot/popfiles.cfg, or a mission another plugin plans for
// the map (AOT_OnPlanMission). It is chosen while the map loads, so its
// spawn points come with the map, and loaded once the configs have run.

// The mission the aot_popfile override or the map list names for a map.
// required: say in the error log when the map list is missing.
bool FindAotListedMission(const char[] mapName, char[] popfile, int maxlen, bool required)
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
    bool found;
    KeyValues config = ImportAotConfig(AOT_POPFILE_CONFIG, "AotPopfiles", required);
    if (config != null)
    {
        config.GetString(mapName, popfile, maxlen);
        TrimString(popfile);
        found = AOT_IsSafePopfile(popfile);
        delete config;
    }
    if (!found)
    {
        popfile[0] = '\0';
    }
    return found;
}

// Whether a map would run as AOT with the current settings (AOT_IsAotMap).
bool IsAotMapName(const char[] mapName)
{
    char popfile[AOT_MAX_MISSION];
    return g_CvarAotEnabled.BoolValue && !IsAotMvmMapName(mapName) && FindAotListedMission(mapName, popfile, sizeof(popfile), false);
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

// Two missions can be meant for a loading map: the listed one and the one a
// plugin plans to switch to. Both get their spawn points, since TF2 refuses
// a mission whose spawn points are not part of the map ("Invalid Where
// argument"). The map runs the listed mission, or the planned one when it
// has none (g_AotPopfile). loadName is the file of the mission the map runs,
// plannedLoad the file of the other one or "". False when the map has no
// complete mission.
bool PlanAotMission(const char[] mapName, char[] loadName, char[] plannedLoad, int maxlen)
{
    char listedMission[AOT_MAX_MISSION];
    bool listed = FindAotListedMission(mapName, listedMission, sizeof(listedMission), false);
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
        return false;
    }
    strcopy(g_AotPopfile, sizeof(g_AotPopfile), planned);
    strcopy(loadName, maxlen, plannedLoad);
    plannedLoad[0] = '\0';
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
// one the aot_popfile override or the map list names now.
void StartAotMission()
{
    if (!g_AotPlanned || g_AotRuntime)
    {
        return;
    }
    char mission[AOT_MAX_MISSION];
    if (!FindAotListedMission(g_AotMap, mission, sizeof(mission), true))
    {
        strcopy(mission, sizeof(mission), g_AotPopfile);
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
    g_AotRuntime = true;
    strcopy(g_AotPopfile, sizeof(g_AotPopfile), mission);
    ServerCommand("tf_mvm_popfile %s", loadName);
    LogMessage("AOT: %s runs mission %s (file %s.pop)", g_AotMap, mission, loadName);
    Call_StartForward(g_AotLoadedForward);
    Call_PushString(g_AotMap);
    Call_PushString(mission);
    Call_Finish();
    return true;
}
