// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_WAVE_FINISH_INCLUDED
    #endinput
#endif
#define _AOT_WAVE_FINISH_INCLUDED

// AOT: a wave won on the objective ends as TF2 ends any won wave.
// Mann vs. Machine has no objective to win a wave with: it is over when its
// robots are gone. AOT moved the mission on with tf_mvm_jump_to_wave instead,
// and that restarts the round: every player spawned again and lost their
// buildings, in King of the Hill and in every other mode with an objective
// (#100). TF2's population manager can also end the running wave by itself
// (CWave::ForceFinish, what its own tf_mvm_nextwave asks for): the robots that
// are left leave the map, and the manager's next look at the wave finds it done.
// The rest is TF2's: "wave complete", the checkpoint, the time between the
// waves, and the victory after the last one. Nobody spawns again but the dead,
// and the map stays as it is; putting it back is payload_reset.inc's part.
//   - Both functions are found by name in the server's library
//     (gamedata/aot.games.txt). Where that is not possible (Windows), or when
//     TF2 has not ended the wave a moment later, the mission moves on with the
//     commands as before, which restarts the round, and the log says on which
//     map and why (blu_attack.inc).
// Included from aot.sp.

#define AOT_WAVE_FUNCTION "CPopulationManager::GetCurrentWave"
#define AOT_FINISH_FUNCTION "CWave::ForceFinish"
// TF2 ends the wave within a few ticks.
#define AOT_WAVE_FINISH_TIMEOUT 3.0

Handle g_AotGetWaveCall;
Handle g_AotFinishWaveCall;
// The wave TF2 was asked to end and has not ended yet, or 0.
int g_AotFinishingWave;

void InitAotWaveFinish()
{
    HookEvent("mvm_wave_complete", OnAotWaveFinished, EventHookMode_Pre);
    HookEvent("mvm_wave_failed", OnAotWaveFinished, EventHookMode_Pre);

    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), "gamedata/%s.txt", AOT_GAMEDATA);
    GameData data = FileExists(path) ? new GameData(AOT_GAMEDATA) : null;
    if (data != null)
    {
        StartPrepSDKCall(SDKCall_Entity);
        if (PrepSDKCall_SetFromConf(data, SDKConf_Signature, AOT_WAVE_FUNCTION))
        {
            PrepSDKCall_SetReturnInfo(SDKType_PlainOldData, SDKPass_Plain);
            g_AotGetWaveCall = EndPrepSDKCall();
        }
        StartPrepSDKCall(SDKCall_Raw);
        if (PrepSDKCall_SetFromConf(data, SDKConf_Signature, AOT_FINISH_FUNCTION))
        {
            g_AotFinishWaveCall = EndPrepSDKCall();
        }
        delete data;
    }
    if (g_AotGetWaveCall == null || g_AotFinishWaveCall == null)
    {
        LogMessage("AOT: %s or %s is not found (gamedata/%s.txt); a wave won on the objective restarts the round", AOT_WAVE_FUNCTION, AOT_FINISH_FUNCTION, AOT_GAMEDATA);
    }
}

void ResetAotWaveFinish()
{
    g_AotFinishingWave = 0;
}

public Action OnAotWaveFinished(Event event, const char[] name, bool dontBroadcast)
{
    if (g_AotFinishingWave > 0)
    {
        AotTrace("aot_wave_finish", "wave=%d result=%s", g_AotFinishingWave, StrEqual(name, "mvm_wave_complete") ? "done" : "reset");
        g_AotFinishingWave = 0;
    }
    return Plugin_Continue;
}

// Asks TF2 to end the running wave as won. False, with the reason, when it
// cannot be asked.
bool FinishAotWave(int wave, char[] why, int maxlen)
{
    if (g_AotGetWaveCall == null || g_AotFinishWaveCall == null)
    {
        strcopy(why, maxlen, "TF2's functions are not found on this server");
        return false;
    }
    int populator = FindEntityByClassname(-1, "info_populator");
    if (populator == -1)
    {
        strcopy(why, maxlen, "the map has no population manager");
        return false;
    }
    Address running = view_as<Address>(SDKCall(g_AotGetWaveCall, populator));
    if (running == Address_Null)
    {
        strcopy(why, maxlen, "the population manager has no running wave");
        return false;
    }
    g_AotFinishingWave = wave;
    SDKCall(g_AotFinishWaveCall, running);
    CreateTimer(AOT_WAVE_FINISH_TIMEOUT, Timer_AotWaveFinish, wave, TIMER_FLAG_NO_MAPCHANGE);
    return true;
}

public Action Timer_AotWaveFinish(Handle timer, any wave)
{
    if (g_AotFinishingWave != wave)
    {
        return Plugin_Stop;
    }
    g_AotFinishingWave = 0;
    if (IsAotWaveRunning() && GetAotWave() == wave)
    {
        AotTrace("aot_wave_finish", "wave=%d result=restart", wave);
        MoveAotWonWave(wave, "TF2 did not end the wave");
    }
    return Plugin_Stop;
}
