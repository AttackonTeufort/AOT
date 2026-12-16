// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_SWEEP_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_SWEEP_INCLUDED

// The AOT host check's sweep: on each map, after the usual check, every
// mission of the catalogue the map offers is loaded in turn with
// AOT_LoadMission, and a few seconds later the plugin looks at what TF2 and
// AOT say they run. One line a mission:
//   [HOSTCHECK] SWEEP-BEGIN map=<map> mission=<name>
//   [HOSTCHECK] SWEEP map=<map> mission=<name> result=<pass|fail>
//               waves=<TF2's wave count>/<the catalogue's> reason=<ok or why>
// then "[HOSTCHECK] SWEEP-DONE map=<map> missions=<n> seconds=<the sweep's>"
// before the next map.
// tools/host-check-sweep.ts also reads the console between SWEEP-BEGIN and
// SWEEP for TF2's own complaints about the file ("Invalid Where argument").
// The catalogue is read straight from configs/aot/missions.cfg, so the sweep
// works with any AOT that has one, whatever natives it has.
// It runs only when data/aot_host_check_sweep.txt exists; its lines, if any,
// are the only missions swept. Included from aot_host_check.sp.

#define SWEEP_FILE "data/aot_host_check_sweep.txt"
#define SWEEP_CATALOGUE "configs/aot/missions.cfg"
// Seconds after AOT_LoadMission before TF2's state is read: tf_mvm_popfile runs
// on the next frame and resets the round, which takes a moment.
#define SWEEP_SETTLE 5.0

ArrayList g_SweepNames;
ArrayList g_SweepWaves;
int g_SweepAt;
bool g_SweepLoaded;
bool g_SweepSaw;
char g_SweepMap[PLATFORM_MAX_PATH];
float g_SweepStartedAt;

// From AOT_OnMissionLoaded: AOT says it now runs this mission.
void SweepSawMission(const char[] mission)
{
    if (g_SweepNames != null && g_SweepAt < g_SweepNames.Length)
    {
        char name[AOT_MAX_MISSION];
        g_SweepNames.GetString(g_SweepAt, name, sizeof(name));
        g_SweepSaw = g_SweepSaw || StrEqual(name, mission, false);
    }
}

// Starts the sweep of the current map; false when there is none to run (no
// sweep file), and the caller goes on to the next map itself.
bool StartSweep(const char[] map)
{
    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), SWEEP_FILE);
    if (!FileExists(path))
    {
        return false;
    }
    strcopy(g_SweepMap, sizeof(g_SweepMap), map);
    delete g_SweepNames;
    delete g_SweepWaves;
    g_SweepNames = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    g_SweepWaves = new ArrayList();
    g_SweepAt = 0;
    g_SweepStartedAt = GetEngineTime();
    ArrayList only = ReadSweepFilter(path);
    if (!ReadSweepCatalogue(map, only))
    {
        PrintToServer("[HOSTCHECK] SWEEP map=%s mission=- result=fail waves=0/0 reason=no catalogue at %s", map, SWEEP_CATALOGUE);
    }
    delete only;
    NextSweepMission();
    return true;
}

// The sweep file's mission names, in lower case; empty for every mission.
ArrayList ReadSweepFilter(const char[] path)
{
    ArrayList only = new ArrayList(ByteCountToCells(AOT_MAX_MISSION));
    char line[AOT_MAX_MISSION];
    File file = OpenFile(path, "r");
    while (file != null && file.ReadLine(line, sizeof(line)))
    {
        TrimString(line);
        if (line[0] != '\0')
        {
            SweepLower(line);
            only.PushString(line);
        }
    }
    delete file;
    return only;
}

void SweepLower(char[] text)
{
    for (int i = 0; text[i] != '\0'; i++)
    {
        text[i] = CharToLower(text[i]);
    }
}

// The catalogue's missions this map offers: those made for every map, and
// those made for this one.
bool ReadSweepCatalogue(const char[] map, ArrayList only)
{
    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), SWEEP_CATALOGUE);
    KeyValues kv = new KeyValues("missions");
    if (!kv.ImportFromFile(path))
    {
        delete kv;
        return false;
    }
    char name[AOT_MAX_MISSION];
    char lowered[AOT_MAX_MISSION];
    char bound[PLATFORM_MAX_PATH];
    if (kv.GotoFirstSubKey())
    {
        do
        {
            kv.GetSectionName(name, sizeof(name));
            kv.GetString("map", bound, sizeof(bound), "");
            strcopy(lowered, sizeof(lowered), name);
            SweepLower(lowered);
            if ((bound[0] == '\0' || StrEqual(bound, map, false)) && (only.Length == 0 || only.FindString(lowered) != -1))
            {
                g_SweepNames.PushString(name);
                g_SweepWaves.Push(kv.GetNum("waves", 0));
            }
        } while (kv.GotoNextKey());
    }
    delete kv;
    return true;
}

void NextSweepMission()
{
    if (g_SweepAt >= g_SweepNames.Length)
    {
        PrintToServer("[HOSTCHECK] SWEEP-DONE map=%s missions=%d seconds=%.0f", g_SweepMap, g_SweepNames.Length, GetEngineTime() - g_SweepStartedAt);
        ChangeToNextMap(g_SweepMap);
        return;
    }
    char name[AOT_MAX_MISSION];
    g_SweepNames.GetString(g_SweepAt, name, sizeof(name));
    PrintToServer("[HOSTCHECK] SWEEP-BEGIN map=%s mission=%s", g_SweepMap, name);
    g_SweepSaw = false;
    // AOT_OnMissionLoaded fires inside the call, so g_SweepSaw is set before it returns.
    g_SweepLoaded = AOT_LoadMission(name);
    CreateTimer(SWEEP_SETTLE, Timer_SweepCheck, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_SweepCheck(Handle timer)
{
    char name[AOT_MAX_MISSION];
    char running[AOT_MAX_MISSION];
    char loadName[PLATFORM_MAX_PATH];
    char popfile[PLATFORM_MAX_PATH];
    char reason[256];
    g_SweepNames.GetString(g_SweepAt, name, sizeof(name));
    OpenSweepMenu();
    int expected = g_SweepWaves.Get(g_SweepAt);
    AOT_GetMission(running, sizeof(running));
    GetRunningPopfile(popfile, sizeof(popfile));
    AOT_GetPopfileLoadName(g_SweepMap, name, loadName, sizeof(loadName));
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    int waves = resource != -1 ? GetEntProp(resource, Prop_Send, "m_nMannVsMachineMaxWaveCount") : 0;
    if (!g_SweepLoaded)
    {
        strcopy(reason, sizeof(reason), "AOT refused it (AOT_LoadMission returned false; its log says why)");
    }
    else if (!g_SweepSaw)
    {
        strcopy(reason, sizeof(reason), "AOT_OnMissionLoaded never named it");
    }
    else if (!StrEqual(running, name, false))
    {
        FormatEx(reason, sizeof(reason), "AOT says it runs %s", running);
    }
    else if (!IsPopfileOf(popfile, loadName))
    {
        if (popfile[0] == '\0')
        {
            strcopy(popfile, sizeof(popfile), "nothing");
        }
        FormatEx(reason, sizeof(reason), "TF2 runs %s, not %s.pop", popfile, loadName);
    }
    else if (waves != expected)
    {
        FormatEx(reason, sizeof(reason), "TF2 counts %d waves, the catalogue %d", waves, expected);
    }
    bool pass = reason[0] == '\0';
    if (pass)
    {
        strcopy(reason, sizeof(reason), "ok");
    }
    PrintToServer("[HOSTCHECK] SWEEP map=%s mission=%s result=%s waves=%d/%d reason=%s",
        g_SweepMap, name, pass ? "pass" : "fail", waves, expected, reason);
    g_SweepAt++;
    NextSweepMission();
    return Plugin_Stop;
}

// A player types !missions after every switch; AOT says in the console what the
// menu had (OpenAotMissionMenu), and host-check-sweep.ts counts those lines.
// The stand-in may be gone by now, so any bot types it.
void OpenSweepMenu()
{
    int typist = GetClientOfUserId(g_StandIn);
    for (int client = 1; client <= MaxClients && typist == 0; client++)
    {
        if (IsClientInGame(client) && IsFakeClient(client) && !IsClientSourceTV(client))
        {
            typist = client;
        }
    }
    if (typist == 0)
    {
        PrintToServer("[HOSTCHECK] no bot could type sm_missions");
        return;
    }
    FakeClientCommand(typist, "sm_missions");
}

// TF2 keeps the file's path as tf_mvm_popfile found it, with or without its folder.
bool IsPopfileOf(const char[] popfile, const char[] loadName)
{
    char file[PLATFORM_MAX_PATH];
    FormatEx(file, sizeof(file), "%s.pop", loadName);
    int at = StrContains(popfile, file, false);
    return at != -1 && strlen(popfile) == at + strlen(file) && (at == 0 || popfile[at - 1] == '/' || popfile[at - 1] == '\\');
}
