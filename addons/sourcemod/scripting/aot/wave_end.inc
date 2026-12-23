// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_WAVE_END_INCLUDED
    #endinput
#endif
#define _AOT_WAVE_END_INCLUDED

// AOT: BLU's humans live through the end of a wave's robots.
// Once the last robot a wave needs is gone (its support robots do not count),
// TF2 kills every living BLU player, on every tick until the wave is over
// (CWave::ActiveWaveUpdate): in Mann vs. Machine these are the support robots
// left on the map. With the humans on BLU the robots play RED, so the kill
// reached only the humans, and the support robots it was meant for lived on
// and kept the wave going: each human died at once and again at every respawn
// until BLU's time ran out (cp_outpost, exp_treacherous_waters, #101).
// TF2 does it in the think of its population manager (info_populator), by
// CTFPlayer::CommitSuicide. While that entity thinks, AOT drops the call for a
// human on BLU. A human's own "kill" or "explode" and a team change come at
// other times and work as always. The wave goes on as before: destroying the
// support robots that are left wins it, and so does the objective.
// The function is found by its name in the server's library
// (gamedata/aot.games.txt). Where that is not possible (Windows) AOT sees the
// first such kill, and from then on, until the wave ends, BLU's humans count
// as dead for the length of that think: one death each, not one per respawn.
// Included from aot.sp.

#define AOT_GAMEDATA "aot.games"
#define AOT_SUICIDE_FUNCTION "CTFPlayer::CommitSuicide"

DynamicDetour g_AotSuicideDetour;
// TF2's population manager is thinking right now.
bool g_AotPopulating;
// This wave's kill was seen, and is in the log.
bool g_AotEndKillSeen;
// The humans that count as dead for the running think.
int g_AotEndHidden[MAXPLAYERS];
int g_AotEndHiddenCount;

void InitAotWaveEnd()
{
    HookEvent("player_death", OnAotWaveEndDeath);
    HookEvent("mvm_begin_wave", OnAotWaveEndReset, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", OnAotWaveEndReset, EventHookMode_PostNoCopy);
    // Before every other handler of the won wave: it fires in the think.
    HookEvent("mvm_wave_complete", OnAotWaveEndWon, EventHookMode_Pre);

    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), "gamedata/%s.txt", AOT_GAMEDATA);
    GameData data = FileExists(path) ? new GameData(AOT_GAMEDATA) : null;
    Address suicide = data != null ? data.GetMemSig(AOT_SUICIDE_FUNCTION) : Address_Null;
    delete data;
    if (suicide != Address_Null)
    {
        g_AotSuicideDetour = new DynamicDetour(suicide, CallConv_THISCALL, ReturnType_Void, ThisPointer_CBaseEntity);
        g_AotSuicideDetour.AddParam(HookParamType_Bool);
        g_AotSuicideDetour.AddParam(HookParamType_Bool);
        if (!g_AotSuicideDetour.Enable(Hook_Pre, OnAotCommitSuicide))
        {
            delete g_AotSuicideDetour;
        }
    }
    if (g_AotSuicideDetour == null)
    {
        LogMessage("AOT: %s is not found (gamedata/%s.txt); humans on BLU can die once when a wave's last robot is gone", AOT_SUICIDE_FUNCTION, AOT_GAMEDATA);
    }
}

void HandleAotWaveEndEntity(int entity, const char[] classname)
{
    if (StrEqual(classname, "info_populator"))
    {
        SDKHook(entity, SDKHook_Think, OnAotPopulatorThink);
        SDKHook(entity, SDKHook_ThinkPost, OnAotPopulatorThinkPost);
    }
}

public void OnAotPopulatorThink(int entity)
{
    g_AotPopulating = true;
    if (g_AotSuicideDetour != null || !g_AotEndKillSeen)
    {
        return;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotBluHuman(client) && GetEntProp(client, Prop_Data, "m_lifeState") == AOT_LIFE_ALIVE)
        {
            SetEntProp(client, Prop_Data, "m_lifeState", AOT_LIFE_DEAD);
            g_AotEndHidden[g_AotEndHiddenCount++] = client;
        }
    }
}

public void OnAotPopulatorThinkPost(int entity)
{
    g_AotPopulating = false;
    ShowAotEndHidden();
}

void ShowAotEndHidden()
{
    for (int index = 0; index < g_AotEndHiddenCount; index++)
    {
        if (IsClientInGame(g_AotEndHidden[index]))
        {
            SetEntProp(g_AotEndHidden[index], Prop_Data, "m_lifeState", AOT_LIFE_ALIVE);
        }
    }
    g_AotEndHiddenCount = 0;
}

public MRESReturn OnAotCommitSuicide(int client, DHookParam params)
{
    if (!IsAotBluHuman(client))
    {
        return MRES_Ignored;
    }
    AotTrace("aot_suicide", "client=%d tick=%d thinking=%d alive=%d explode=%d force=%d", client, GetGameTickCount(), g_AotPopulating, IsPlayerAlive(client), params.Get(1), params.Get(2));
    if (!g_AotPopulating)
    {
        return MRES_Ignored;
    }
    NoteAotEndKill("stopped");
    return MRES_Supercede;
}

public void OnAotWaveEndDeath(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (!IsAotBluHuman(client))
    {
        return;
    }
    char weapon[32];
    event.GetString("weapon_logclassname", weapon, sizeof(weapon));
    AotTrace("aot_human_death", "client=%d tick=%d thinking=%d attacker=%d inflictor=%d weapon=%s custom=%d bits=%d", client, GetGameTickCount(), g_AotPopulating,
        GetClientOfUserId(event.GetInt("attacker")), event.GetInt("inflictor_entindex"), weapon, event.GetInt("customkill"), event.GetInt("damagebits"));
    if (g_AotPopulating)
    {
        NoteAotEndKill("seen");
    }
}

void NoteAotEndKill(const char[] how)
{
    if (g_AotEndKillSeen)
    {
        return;
    }
    g_AotEndKillSeen = true;
    LogMessage("AOT: the last robot wave %d needs is gone on %s and TF2 kills BLU's players; AOT keeps the humans alive", GetAotWave(), g_AotMap);
    AotTrace("aot_wave_kill", "wave=%d how=%s", GetAotWave(), how);
}

public Action OnAotWaveEndWon(Event event, const char[] name, bool dontBroadcast)
{
    ShowAotEndHidden();
    g_AotEndKillSeen = false;
    return Plugin_Continue;
}

public void OnAotWaveEndReset(Event event, const char[] name, bool dontBroadcast)
{
    g_AotEndKillSeen = false;
}
