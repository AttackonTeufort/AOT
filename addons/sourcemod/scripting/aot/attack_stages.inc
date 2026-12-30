// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ATTACK_STAGES_INCLUDED
    #endinput
#endif
#define _AOT_ATTACK_STAGES_INCLUDED

// AOT: the stages of a map, while the humans attack as BLU (blu_attack.inc).
// Any map whose rounds have an order plays in stages: a
// team_control_point_round for each, in the order of their priority. AOT
// reads them from the map's own entities, with no list of maps: Dustbowl,
// Gold Rush, Egypt, Pipeline and Workshop maps alike. In a
// normal match BLU wins a stage and the next one starts. Every round end in
// Mann vs. Machine loses the wave, so until 1.5.0 each wave was the first
// stage again. Now each wave is one stage, in order:
//   - wave 1 is stage 1, wave 2 is stage 2, and after the last stage comes
//     stage 1 again, until the mission's waves are done;
//   - a won wave restarts the round without a word of it to the players
//     (payload_reset.inc) and the next stage is played; a lost wave starts
//     the same stage again;
//   - AOT asks TF2 for the stage by its name with TF2's own tf_playround,
//     before the round starts. TF2 then picks the stage's spawn points,
//     control points and HUD, as after any stage;
//   - what the map itself did on the way to that stage (gates, spawn rooms,
//     the cart's place) is made good by attack_replay.inc.
// A stage whose robots would start off the navigation mesh is left out
// (nav_reach.inc): TF2 makes no robot there, and the wave would be empty. With
// one stage left every wave is that one, the map's first (ctf_haarp).
// A map whose rounds have no order (Hydro's are all of one priority) keeps
// TF2's own pick. Included from aot.sp.

#define AOT_MAX_STAGES 8
// A round's entities are read this long after its start.
#define AOT_STAGE_READ_DELAY 0.5
// A won or lost wave gets this long to bring its own restart.
#define AOT_STAGE_CHECK_DELAY 6.0
// Restarts AOT asks for to get a stage, before it gives up on it.
#define AOT_STAGE_MAX_TRIES 2

// The map's team_control_point_round entities, the first stage first.
int g_AotStageRounds[AOT_MAX_STAGES] = {INVALID_ENT_REFERENCE, ...};
// 0 on a map without stages; the stage being played counts from 0.
int g_AotStageCount;
int g_AotStage = -1;
float g_AotStageReadAt;
float g_AotStageCheckAt;
int g_AotStageTries;
// This map's stage names were refused (AreAotStageNamesPlain); logged once.
bool g_AotStageNamesRefused;

void InitAotAttackStages()
{
    HookEvent("teamplay_round_start", OnAotStageRoundStart, EventHookMode_PostNoCopy);
    HookEvent("mvm_begin_wave", OnAotStageWaveBegin, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_complete", OnAotStageWaveEnd, EventHookMode_PostNoCopy);
    HookEvent("mvm_wave_failed", OnAotStageWaveEnd, EventHookMode_PostNoCopy);
    InitAotStageReplay();
}

// Every map (aot.sp).
void ResetAotAttackStages()
{
    g_AotStageCount = 0;
    g_AotStage = -1;
    g_AotStageReadAt = 0.0;
    g_AotStageCheckAt = 0.0;
    g_AotStageTries = 0;
    g_AotStageNamesRefused = false;
    ClearAotStageReplay();
}

public void OnAotStageRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    ClearAotStageReplay();
    g_AotStageCount = 0;
    g_AotStage = -1;
    g_AotStageReadAt = GetGameTime() + AOT_STAGE_READ_DELAY;
}

public void OnAotStageWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    if (g_AotStage > 0 && IsAotBluAttack())
    {
        HoldAotStageForWave();
    }
}

public void OnAotStageWaveEnd(Event event, const char[] name, bool dontBroadcast)
{
    g_AotStageCheckAt = GetGameTime() + AOT_STAGE_CHECK_DELAY;
}

// On the play modes' tick (modes.inc).
void TickAotStages()
{
    if (!IsAotBluAttack() || !AreAotMapRulesWanted())
    {
        return;
    }
    float now = GetGameTime();
    if (g_AotStageReadAt > 0.0 && now >= g_AotStageReadAt)
    {
        g_AotStageReadAt = 0.0;
        ReadAotStages();
    }
    if (g_AotStageCount > 1)
    {
        TickAotStageReplay();
        CheckAotStage();
    }
}

// ---- The stages of the map ----------------------------------------------------------

// A round just started: its stages, the one TF2 plays and the one it should.
void ReadAotStages()
{
    FindAotStages();
    if (g_AotStageCount < 2)
    {
        return;
    }
    g_AotStage = FindAotPlayedStage();
    int wanted = GetAotWantedStage();
    char name[64];
    GetAotStageName(g_AotStage, name, sizeof(name));
    LogMessage("AOT: %s plays stage %d of %d (%s) for wave %d", g_AotMap, g_AotStage + 1, g_AotStageCount, name, GetAotWave());
    AotTrace("aot_stage", "wave=%d stage=%d of=%d wanted=%d round=%s", GetAotWave(), g_AotStage + 1, g_AotStageCount, wanted + 1, name);
    // Whatever restarts this round (a lost wave), the stage stays.
    if (!AskAotStage(wanted) || g_AotStage != wanted)
    {
        return;
    }
    g_AotStageTries = 0;
    if (g_AotStage > 0 && !IsAotWaveRunning())
    {
        StartAotStageReplay();
    }
}

// The rounds by priority, the highest first: TF2 plays them in that order.
void FindAotStages()
{
    g_AotStageCount = 0;
    int priorities[AOT_MAX_STAGES];
    char name[64];
    int round = -1;
    while (g_AotStageCount < AOT_MAX_STAGES && (round = FindEntityByClassname(round, "team_control_point_round")) != -1)
    {
        GetEntPropString(round, Prop_Data, "m_iName", name, sizeof(name));
        if (GetEntProp(round, Prop_Data, "m_bDisabled") || IsAotNavStageMissed(name))
        {
            continue;
        }
        int priority = GetEntProp(round, Prop_Data, "m_nPriority");
        int slot = g_AotStageCount;
        while (slot > 0 && priorities[slot - 1] <= priority)
        {
            if (priorities[slot - 1] == priority)
            {
                // No order: TF2 picks one of them.
                g_AotStageCount = 0;
                return;
            }
            priorities[slot] = priorities[slot - 1];
            g_AotStageRounds[slot] = g_AotStageRounds[slot - 1];
            slot--;
        }
        priorities[slot] = priority;
        g_AotStageRounds[slot] = AotEntRef(round);
        g_AotStageCount++;
    }
    if (g_AotStageCount > 1 && !AreAotStageNamesPlain())
    {
        g_AotStageCount = 0;
    }
}

// Every stage's name is one plain word (command_words.inc): AOT hands it to
// the server in tf_playround. A map whose rounds have other names plays
// without stages, as a map whose rounds have no order.
bool AreAotStageNamesPlain()
{
    char name[64];
    for (int stage = 0; stage < g_AotStageCount; stage++)
    {
        GetAotStageName(stage, name, sizeof(name));
        if (!IsAotCommandWord(name))
        {
            RefuseAotStageNames(stage);
            return false;
        }
    }
    return true;
}

void RefuseAotStageNames(int stage)
{
    if (!g_AotStageNamesRefused)
    {
        g_AotStageNamesRefused = true;
        LogError("AOT: %s plays without stages: the name of its stage %d is not a plain name (letters, digits, _ - . only)", g_AotMap, stage + 1);
    }
}

// The stage whose first point is in TF2's running round; -1 when none is.
int FindAotPlayedStage()
{
    int resource = GetAotObjectiveResource();
    if (resource == -1 || !GetEntProp(resource, Prop_Send, "m_bPlayingMiniRounds"))
    {
        return -1;
    }
    int point = -1;
    char name[64];
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
        if (index < 0 || index >= AOT_MAX_POINTS || !GetEntProp(resource, Prop_Send, "m_bInMiniRound", _, index))
        {
            continue;
        }
        GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
        for (int stage = 0; stage < g_AotStageCount; stage++)
        {
            if (IsAotStagePoint(stage, name))
            {
                return stage;
            }
        }
    }
    return -1;
}

// The control point with this name belongs to the stage.
bool IsAotStagePoint(int stage, const char[] name)
{
    int round = stage >= 0 && stage < g_AotStageCount ? EntRefToEntIndex(g_AotStageRounds[stage]) : INVALID_ENT_REFERENCE;
    if (round == INVALID_ENT_REFERENCE || name[0] == '\0')
    {
        return false;
    }
    char points[256];
    char padded[258];
    char wanted[70];
    GetEntPropString(round, Prop_Data, "m_iszCPNames", points, sizeof(points));
    FormatEx(padded, sizeof(padded), " %s ", points);
    FormatEx(wanted, sizeof(wanted), " %s ", name);
    return StrContains(padded, wanted, false) != -1;
}

// A control point of a stage before the one being played: BLU took it.
bool IsAotEarlierStagePoint(int point)
{
    if (g_AotStage < 1 || !IsAotBluAttack())
    {
        return false;
    }
    char name[64];
    GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
    for (int stage = 0; stage < g_AotStage; stage++)
    {
        if (IsAotStagePoint(stage, name))
        {
            return true;
        }
    }
    return false;
}

void GetAotStageName(int stage, char[] name, int maxlen)
{
    strcopy(name, maxlen, "none");
    int round = stage >= 0 && stage < g_AotStageCount ? EntRefToEntIndex(g_AotStageRounds[stage]) : INVALID_ENT_REFERENCE;
    if (round != INVALID_ENT_REFERENCE)
    {
        GetEntPropString(round, Prop_Data, "m_iName", name, maxlen);
    }
}

// ---- The stage of a wave ------------------------------------------------------------

// This map plays in stages right now.
bool HasAotStages()
{
    return g_AotStageCount > 1 && IsAotBluAttack();
}

// The stage being played, from 0; -1 on a map without stages.
int GetAotStage()
{
    return g_AotStage;
}

// A round just started, and TickAotStages has yet to read its stage.
bool IsAotStageReadDue()
{
    return g_AotStageReadAt > 0.0 && IsAotBluAttack();
}

// The stage the mission's current wave is played on.
int GetAotWantedStage()
{
    return GetAotStageOfWave(GetAotWave());
}

int GetAotStageOfWave(int wave)
{
    return wave > 1 ? (wave - 1) % g_AotStageCount : 0;
}

// BLU won a wave: TF2's jump to the next one restarts the round, and that
// restart already plays the next wave's stage (blu_attack.inc).
void AskAotStageForWave(int wave)
{
    if (HasAotStages())
    {
        int stage = GetAotStageOfWave(wave);
        if (!AskAotStage(stage))
        {
            return;
        }
        AotChatAll("Wave %d is played on stage %d of %d.", wave, stage + 1, g_AotStageCount);
    }
}

// The mission moved on to a wave of another stage.
bool IsAotStageChangeDue()
{
    return HasAotStages() && g_AotStage != GetAotWantedStage();
}

// TF2 plays this stage at its next round start. tf_playround also asks for a
// restart in five seconds; AOT restarts the round itself. The name is checked
// again, as the map can rename the round after its start: when it is not a
// plain name, the map plays on without stages and this is false.
bool AskAotStage(int stage)
{
    char name[64];
    GetAotStageName(stage, name, sizeof(name));
    if (!IsAotCommandWord(name))
    {
        RefuseAotStageNames(stage);
        g_AotStageCount = 0;
        return false;
    }
    RunAotCheatCommand("tf_playround", name);
    ConVar restart = FindConVar("mp_restartgame");
    if (restart != null)
    {
        restart.IntValue = 0;
    }
    return true;
}

// Between waves, with the wrong stage on: the mission started over (a new
// mission, a vote), or TF2 picked another one. The round restarts by a jump to
// the same wave. A restart by a round win here would start the wave at once:
// TF2 lets a round wait for the players only after a wave was played, or after
// a jump (SetAllowBetweenRounds in the SDK's JumpToWave).
void CheckAotStage()
{
    if (GameRules_GetRoundState() != RoundState_BetweenRounds || GetGameTime() < g_AotStageCheckAt || g_AotCartResetting || g_AotMissionWon || !IsAotStageChangeDue())
    {
        return;
    }
    g_AotStageCheckAt = GetGameTime() + AOT_STAGE_CHECK_DELAY;
    int wanted = GetAotWantedStage();
    if (g_AotStageTries >= AOT_STAGE_MAX_TRIES)
    {
        if (g_AotStageTries == AOT_STAGE_MAX_TRIES)
        {
            g_AotStageTries++;
            LogError("AOT: TF2 does not play stage %d of %s; wave %d is on stage %d", wanted + 1, g_AotMap, GetAotWave(), g_AotStage + 1);
        }
        return;
    }
    g_AotStageTries++;
    LogMessage("AOT: wave %d of %s belongs on stage %d, not %d; the round restarts there", GetAotWave(), g_AotMap, wanted + 1, g_AotStage + 1);
    AotTrace("aot_stage_change", "wave=%d from=%d to=%d", GetAotWave(), g_AotStage + 1, wanted + 1);
    if (!AskAotStage(wanted))
    {
        return;
    }
    CollectAotLeftoverCash();
    char wave[8];
    IntToString(GetAotWave(), wave, sizeof(wave));
    RunAotCheatCommand("tf_mvm_jump_to_wave", wave);
}
