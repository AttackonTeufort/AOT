// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Who sounds like a robot (#105). With the humans on BLU, in the first wave,
// this plays TF2's robot step, voice and fall from the stand-in human, and a
// human's step and voice from a robot on RED, first with AOT's swap off, then
// with it on. Its own sound hook runs after AOT's, and SourceMod calls no
// later hook for a sound an earlier one changed: with the swap off it has to
// see all of them as they were, with the swap on none.
//   [HOSTCHECK] SOUNDS map=<map> made=<sounds played> off=<seen as they were
//               with the swap off> on=<the same with it on> robot=<a robot
//               was there> played=<robot sounds of the stand-in's own that
//               came through in SOUNDS_WATCH seconds> ok=<0|1>
// aot_host_check.sp calls SoundsSawWaveBegin(); tools/host-check-sounds.ts reads it.

#define SOUNDS_AFTER 8.0
// AOT reads its switch on a tick of a second.
#define SOUNDS_SETTLE 3.0
#define SOUNDS_WATCH 20.0

bool g_SoundsDone;
int g_SoundsStep;
int g_SoundsMade;
int g_SoundsSeen[2];
int g_SoundsPlayed;
bool g_SoundsRobot;
bool g_SoundsProbing;
char g_SoundsWanted[64];

void SoundsSawWaveBegin()
{
    if (g_SoundsDone || HumanSide() != view_as<int>(TFTeam_Blue) || FindConVar("aot_blu_human_sounds") == null)
    {
        return;
    }
    g_SoundsDone = true;
    g_SoundsStep = 0;
    g_SoundsMade = 0;
    g_SoundsSeen[0] = 0;
    g_SoundsSeen[1] = 0;
    g_SoundsPlayed = 0;
    AddNormalSoundHook(OnSoundsSound);
    CreateTimer(SOUNDS_AFTER, Timer_Sounds, _, TIMER_FLAG_NO_MAPCHANGE);
}

// A new map in the same server run.
void SoundsMapStart()
{
    if (g_SoundsDone)
    {
        RemoveNormalSoundHook(OnSoundsSound);
    }
    g_SoundsDone = false;
}

public Action Timer_Sounds(Handle timer)
{
    ConVar swap = FindConVar("aot_blu_human_sounds");
    g_SoundsStep++;
    if (g_SoundsStep == 1)
    {
        swap.SetInt(0);
        CreateTimer(SOUNDS_SETTLE, Timer_Sounds, _, TIMER_FLAG_NO_MAPCHANGE);
    }
    else if (g_SoundsStep == 2)
    {
        PlaySounds(0);
        swap.SetInt(1);
        CreateTimer(SOUNDS_SETTLE, Timer_Sounds, _, TIMER_FLAG_NO_MAPCHANGE);
    }
    else if (g_SoundsStep == 3)
    {
        PlaySounds(1);
        g_SoundsPlayed = 0;
        CreateTimer(SOUNDS_WATCH, Timer_Sounds, _, TIMER_FLAG_NO_MAPCHANGE);
    }
    else
    {
        char map[PLATFORM_MAX_PATH];
        GetCurrentMap(map, sizeof(map));
        bool ok = g_SoundsMade > 0 && g_SoundsSeen[0] == g_SoundsMade && g_SoundsSeen[1] == 0 && g_SoundsPlayed == 0;
        PrintToServer("[HOSTCHECK] SOUNDS map=%s made=%d off=%d on=%d robot=%d played=%d ok=%d", map, g_SoundsMade, g_SoundsSeen[0], g_SoundsSeen[1], g_SoundsRobot, g_SoundsPlayed, ok);
    }
    return Plugin_Stop;
}

void PlaySounds(int swapped)
{
    int human = GetClientOfUserId(g_StandIn);
    int robot;
    for (int client = 1; client <= MaxClients && robot == 0; client++)
    {
        if (IsClientInGame(client) && AOT_IsMissionBot(client) && IsPlayerAlive(client) && GetClientTeam(client) == view_as<int>(TFTeam_Red)
            && !GetEntProp(client, Prop_Send, "m_bIsMiniBoss") && !TF2_IsPlayerInCondition(client, TFCond_Disguised))
        {
            robot = client;
        }
    }
    // Both rounds play the same sounds: a robot that is there for one only
    // would leave the counts apart.
    if (swapped == 0)
    {
        g_SoundsRobot = robot != 0;
    }
    int made;
    if (human > 0)
    {
        made += PlayGameSound(swapped, human, "MVM.BotStep", "robostep");
        made += PlayGameSound(swapped, human, "MVM.FallDamageBots", "mvm_fallpain");
        made += PlayVoice(swapped, human, "vo/mvm/norm/heavy_mvm_painsevere01.mp3");
    }
    if (robot > 0 && g_SoundsRobot)
    {
        made += PlayGameSound(swapped, robot, "Concrete.StepLeft", "concrete");
        made += PlayVoice(swapped, robot, "vo/heavy_painsevere01.mp3");
    }
    if (swapped == 0)
    {
        g_SoundsMade = made;
    }
}

int PlayGameSound(int swapped, int client, const char[] entry, const char[] wanted)
{
    PrecacheScriptSound(entry);
    strcopy(g_SoundsWanted, sizeof(g_SoundsWanted), wanted);
    g_SoundsProbing = true;
    int before = g_SoundsSeen[swapped];
    EmitGameSoundToAll(entry, client);
    return EndSound(swapped, before, entry);
}

int PlayVoice(int swapped, int client, const char[] sample)
{
    PrecacheSound(sample);
    strcopy(g_SoundsWanted, sizeof(g_SoundsWanted), sample);
    g_SoundsProbing = true;
    int before = g_SoundsSeen[swapped];
    EmitSoundToAll(sample, client, SNDCHAN_VOICE);
    return EndSound(swapped, before, sample);
}

int EndSound(int swapped, int before, const char[] what)
{
    g_SoundsProbing = false;
    PrintToServer("[HOSTCHECK] sound %s, swap %s: %s", what, swapped ? "on" : "off", g_SoundsSeen[swapped] > before ? "as it was" : "changed");
    return 1;
}

public Action OnSoundsSound(int clients[MAXPLAYERS], int &numClients, char sample[PLATFORM_MAX_PATH], int &entity, int &channel, float &volume, int &level, int &pitch, int &flags, char soundEntry[PLATFORM_MAX_PATH], int &seed)
{
    if (g_SoundsProbing)
    {
        if (StrContains(sample, g_SoundsWanted, false) != -1)
        {
            g_SoundsSeen[g_SoundsStep == 3 ? 1 : 0]++;
            g_SoundsProbing = false;
        }
        return Plugin_Continue;
    }
    if (g_SoundsStep == 3 && entity > 0 && entity == GetClientOfUserId(g_StandIn)
        && (StrContains(sample, "robostep", false) != -1 || StrContains(sample, "vo/mvm/", false) != -1 || StrContains(sample, "mvm_fallpain", false) != -1))
    {
        g_SoundsPlayed++;
        PrintToServer("[HOSTCHECK] the human on BLU made a robot's sound: %s", sample);
    }
    return Plugin_Continue;
}
