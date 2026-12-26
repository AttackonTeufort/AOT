// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HUMAN_SOUNDS_INCLUDED
    #endinput
#endif
#define _AOT_HUMAN_SOUNDS_INCLUDED

// AOT: a human on BLU sounds like a human, a robot on RED like a robot (#105).
// In Mann vs. Machine TF2 reads who is a robot from the team: everyone on BLU
// gets the robots' steps, voice, death and fall sounds, and everyone on RED
// the humans' (CTFPlayer::GetOverrideStepSound, GetSceneSoundToken and
// DeathSound in Valve's tf_player_shared.cpp and tf_player.cpp).
//   - Voice, pain, death and falling are made by the server, so the sound is
//     swapped as it is sent: the robots' voice files are the humans' own with
//     "mvm" in their names. A robot that dies on RED also set off the sting
//     TF2 plays for a dead teammate (MVM.PlayerDied); it dies as a robot now.
//   - Steps are made by each player's own game for every player it sees, and
//     by the server only for players out of sight (CBasePlayer::PlayStepSound).
//     A player's game makes none while sv_footsteps is 0 there, so AOT tells
//     each human's game that (the server's own value stays), asks the game
//     whether it took it, and from then on sends that player every step within
//     AOT_STEP_RANGE. A game that did not take it keeps its own steps, so
//     nobody goes without.
// What the server cannot know is the ground under a player's feet: a human's
// step on BLU sounds like concrete, or like water when wading.
// Included from aot.sp.

// How far a step is sent: TF2's steps have faded out by then.
#define AOT_STEP_RANGE 2000.0
// Seconds a player's game has to answer, and how often it is asked.
#define AOT_STEP_ANSWER 5.0
#define AOT_STEP_TRIES 4

// Whether a player's game leaves the steps to the server.
#define AOT_STEPS_OWN 0
#define AOT_STEPS_ASKED 1
#define AOT_STEPS_SERVER 2

ConVar g_CvarAotHumanSounds;
ConVar g_CvarAotFootsteps;
// The swap runs now: humans may be on BLU.
bool g_AotHumanSoundsOn;
int g_AotSteps[MAXPLAYERS + 1];
int g_AotStepTries[MAXPLAYERS + 1];
float g_AotStepAskedAt[MAXPLAYERS + 1];
bool g_AotStepLeft[MAXPLAYERS + 1];
// A wave ran at the last tick: the log line comes once per wave.
bool g_AotHumanSoundsWave;

char g_AotHumanSoundEntries[][] = {
    "Concrete.StepLeft", "Concrete.StepRight", "Water.StepLeft", "Water.StepRight", "Wade.StepLeft", "Wade.StepRight",
    "Player.FallDamage"
};

char g_AotSoundClasses[][] = {"", "Scout", "Sniper", "Soldier", "Demoman", "Medic", "Heavy", "Pyro", "Spy", "Engineer"};

void InitAotHumanSounds()
{
    g_CvarAotHumanSounds = CreateConVar("aot_blu_human_sounds", "1", "Humans on BLU have human steps, voices and death sounds, and robots on RED the robots' (0: TF2's own, by team)", _, true, 0.0, true, 1.0);
    g_CvarAotFootsteps = FindConVar("sv_footsteps");
    AddNormalSoundHook(OnAotHumanSound);
}

// Each map, once the configs have run. A map change gives every game the
// server's own values again.
void StartAotHumanSounds()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        ForgetAotHumanSoundsClient(client);
    }
    g_AotHumanSoundsWave = false;
    for (int i = 0; i < sizeof(g_AotHumanSoundEntries); i++)
    {
        PrecacheScriptSound(g_AotHumanSoundEntries[i]);
    }
    char entry[32];
    for (int index = 1; index < sizeof(g_AotSoundClasses); index++)
    {
        FormatEx(entry, sizeof(entry), "%s.MVM_Death", g_AotSoundClasses[index]);
        PrecacheScriptSound(entry);
    }
}

void ForgetAotHumanSoundsClient(int client)
{
    g_AotSteps[client] = AOT_STEPS_OWN;
    g_AotStepTries[client] = 0;
    g_AotStepAskedAt[client] = 0.0;
}

// On the play modes' tick.
void TickAotHumanSounds()
{
    g_AotHumanSoundsOn = g_CvarAotHumanSounds.BoolValue && (IsAotLoadedBlu() || AotModeAllowsBluHumans());
    if (!g_AotHumanSoundsOn || g_CvarAotFootsteps == null || !g_CvarAotFootsteps.BoolValue)
    {
        GiveBackAotSteps();
        return;
    }
    int humans;
    int served;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotClient(client) || IsFakeClient(client))
        {
            continue;
        }
        AskAotServerSteps(client);
        humans++;
        served += g_AotSteps[client] == AOT_STEPS_SERVER ? 1 : 0;
    }
    bool wave = IsAotWaveRunning();
    if (wave && !g_AotHumanSoundsWave)
    {
        LogMessage("AOT: humans on BLU sound like humans on %s: the server makes the steps for %d of %d players", g_AotMap, served, humans);
    }
    g_AotHumanSoundsWave = wave;
}

// ---- Who makes the steps --------------------------------------------------------

void AskAotServerSteps(int client)
{
    float now = GetGameTime();
    if (g_AotSteps[client] == AOT_STEPS_SERVER || g_AotStepTries[client] >= AOT_STEP_TRIES
        || (g_AotSteps[client] == AOT_STEPS_ASKED && now - g_AotStepAskedAt[client] < AOT_STEP_ANSWER))
    {
        return;
    }
    g_AotSteps[client] = AOT_STEPS_ASKED;
    g_AotStepTries[client]++;
    g_AotStepAskedAt[client] = now;
    SendConVarValue(client, g_CvarAotFootsteps, "0");
    QueryClientConVar(client, "sv_footsteps", OnAotFootstepsAnswer);
}

public void OnAotFootstepsAnswer(QueryCookie cookie, int client, ConVarQueryResult result, const char[] name, const char[] value)
{
    if (!IsAotClient(client) || g_AotSteps[client] != AOT_STEPS_ASKED)
    {
        return;
    }
    bool took = result == ConVarQuery_Okay && StringToFloat(value) == 0.0;
    if (took)
    {
        g_AotSteps[client] = AOT_STEPS_SERVER;
    }
    AotTrace("human_steps", "client=%d took=%d result=%d value=%s try=%d", client, took, result, value, g_AotStepTries[client]);
    if (!took && g_AotStepTries[client] >= AOT_STEP_TRIES)
    {
        LogMessage("AOT: a player's game keeps its own steps (sv_footsteps there: answer %d, value \"%s\")", result, value);
    }
}

// The mode is over, or the plugin unloads: every game makes its steps again.
void GiveBackAotSteps()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (g_AotSteps[client] != AOT_STEPS_OWN && IsAotClient(client) && !IsFakeClient(client) && g_CvarAotFootsteps != null)
        {
            char value[16];
            g_CvarAotFootsteps.GetString(value, sizeof(value));
            SendConVarValue(client, g_CvarAotFootsteps, value);
        }
        ForgetAotHumanSoundsClient(client);
    }
}

// ---- The sounds -------------------------------------------------------------------

public Action OnAotHumanSound(int clients[MAXPLAYERS], int &numClients, char sample[PLATFORM_MAX_PATH], int &entity, int &channel, float &volume, int &level, int &pitch, int &flags, char soundEntry[PLATFORM_MAX_PATH], int &seed)
{
    if (!IsAotClient(entity))
    {
        return Plugin_Continue;
    }
    if (StrContains(sample, "vo/", false) != -1)
    {
        if (g_AotHumanSoundsOn && SwapAotVoice(entity, sample))
        {
            return Plugin_Changed;
        }
        LoadAotRobotLine(sample);
        return Plugin_Continue;
    }
    if (!g_AotHumanSoundsOn)
    {
        return Plugin_Continue;
    }
    if (StrContains(sample, "step", false) != -1)
    {
        bool swapped = SwapAotStep(entity, sample, volume, level, pitch);
        bool added = AddAotStepListeners(entity, clients, numClients);
        return swapped || added ? Plugin_Changed : Plugin_Continue;
    }
    char entry[32];
    if (StrContains(sample, "mvm_fallpain", false) != -1 && IsAotBluHuman(entity))
    {
        entry = "Player.FallDamage";
    }
    else if (StrContains(sample, "pl_fallpain", false) != -1 && IsAotSoundRobot(entity))
    {
        entry = "MVM.FallDamageBots";
    }
    else if (StrContains(sample, "mvm_player_died", false) != -1 && IsAotSoundRobot(entity))
    {
        FormatEx(entry, sizeof(entry), "%s.MVM_Death", g_AotSoundClasses[view_as<int>(TF2_GetPlayerClass(entity))]);
    }
    if (entry[0] == '\0' || !UseAotSound(entity, entry, sample, channel, volume, level, pitch))
    {
        return Plugin_Continue;
    }
    return Plugin_Changed;
}

// A robot of the mission's while the robots play RED.
bool IsAotSoundRobot(int client)
{
    return IsAotRobotsRed() && IsAotMissionBot(client) && GetClientTeam(client) == view_as<int>(TFTeam_Red);
}

// A game sound entry in place of the sound that was about to play.
bool UseAotSound(int client, const char[] entry, char sample[PLATFORM_MAX_PATH], int &channel, float &volume, int &level, int &pitch)
{
    char wave[PLATFORM_MAX_PATH];
    int newChannel;
    int newLevel;
    int newPitch;
    float newVolume;
    if (!GetGameSoundParams(entry, newChannel, newLevel, newVolume, newPitch, wave, sizeof(wave)))
    {
        return false;
    }
    TraceAotSound(client, sample, wave);
    PrecacheSound(wave);
    strcopy(sample, sizeof(sample), wave);
    channel = newChannel;
    volume = newVolume;
    level = newLevel;
    pitch = newPitch;
    return true;
}

void TraceAotSound(int client, const char[] from, const char[] to)
{
    AotTrace("human_sound", "who=%s client=%d from=%s to=%s", IsAotHuman(client) ? "human" : "robot", client, from, to);
}

bool SwapAotStep(int walker, char sample[PLATFORM_MAX_PATH], float &volume, int &level, int &pitch)
{
    bool robotStep = StrContains(sample, "robostep", false) != -1;
    char entry[32];
    if (robotStep && IsAotBluHuman(walker))
    {
        // One foot, then the other. Knee-deep and waist-deep as TF2 has them
        // (CBasePlayer::UpdateStepSound).
        g_AotStepLeft[walker] = !g_AotStepLeft[walker];
        int water = GetEntProp(walker, Prop_Data, "m_nWaterLevel");
        FormatEx(entry, sizeof(entry), "%s.Step%s", water >= 2 ? "Wade" : (water == 1 ? "Water" : "Concrete"), g_AotStepLeft[walker] ? "Left" : "Right");
    }
    else if (!robotStep && IsAotSoundRobot(walker) && !GetEntProp(walker, Prop_Send, "m_bIsMiniBoss") && !TF2_IsPlayerInCondition(walker, TFCond_Disguised))
    {
        entry = "MVM.BotStep";
    }
    // The step stays on the body's channel, as TF2 plays every step.
    int channel;
    return entry[0] != '\0' && UseAotSound(walker, entry, sample, channel, volume, level, pitch);
}

// Everyone near who has no steps of their own, the walker too. TF2 leaves out
// all who see the walker: their games were to make the step.
bool AddAotStepListeners(int walker, int clients[MAXPLAYERS], int &numClients)
{
    bool hears[MAXPLAYERS + 1];
    for (int i = 0; i < numClients; i++)
    {
        hears[clients[i]] = true;
    }
    float from[3];
    float at[3];
    GetClientAbsOrigin(walker, from);
    int before = numClients;
    for (int client = 1; client <= MaxClients && numClients < MAXPLAYERS; client++)
    {
        if (g_AotSteps[client] != AOT_STEPS_SERVER || hears[client] || !IsClientInGame(client))
        {
            continue;
        }
        GetClientAbsOrigin(client, at);
        if (GetVectorDistance(from, at, true) <= AOT_STEP_RANGE * AOT_STEP_RANGE)
        {
            clients[numClients++] = client;
        }
    }
    return numClients > before;
}

// ---- Voices -------------------------------------------------------------------------

// The robots' line for vo/heavy_painsevere01.mp3 is
// vo/mvm/norm/heavy_mvm_painsevere01.mp3, a giant's
// vo/mvm/mght/heavy_mvm_m_painsevere01.mp3.
bool SwapAotVoice(int speaker, char sample[PLATFORM_MAX_PATH])
{
    bool robotLine = StrContains(sample, "vo/mvm/", false) != -1;
    char line[PLATFORM_MAX_PATH];
    bool found;
    if (robotLine && IsAotBluHuman(speaker))
    {
        found = FindAotHumanLine(sample, line);
    }
    else if (!robotLine && IsAotSoundRobot(speaker))
    {
        found = (GetEntProp(speaker, Prop_Send, "m_bIsMiniBoss") && FindAotRobotLine(sample, "mght", "_mvm_m_", line)) || FindAotRobotLine(sample, "norm", "_mvm_", line);
    }
    if (!found)
    {
        return false;
    }
    TraceAotSound(speaker, sample, line);
    PrecacheSound(line);
    strcopy(sample, sizeof(sample), line);
    return true;
}

// TF2 leaves out many of the robot Sniper's and Spy's lines when it loads a
// map's sounds, and the server drops a sound that is not loaded (#126). Each is
// loaded as it is first said, on any map: all of them at map start would take
// thousands of the 16384 places a server has for sounds.
void LoadAotRobotLine(const char[] sample)
{
    if (StrContains(sample, "vo/mvm/", false) != -1 && !IsSoundPrecached(sample))
    {
        PrecacheSound(sample);
        AotTrace("robot_line_loaded", "line=%s", sample);
    }
}

bool FindAotHumanLine(const char[] sample, char line[PLATFORM_MAX_PATH])
{
    strcopy(line, sizeof(line), sample);
    // Two of the Engineer's lines are not named as the rest are.
    ReplaceString(line, sizeof(line), "vo/mvm/norm/dominationengineer_mvm", "vo/engineer_dominationengineer", false);
    ReplaceString(line, sizeof(line), "vo/mvm/norm/", "vo/", false);
    ReplaceString(line, sizeof(line), "vo/mvm/mght/", "vo/", false);
    if (ReplaceString(line, sizeof(line), "_mvm_m_", "_", false) == 0)
    {
        ReplaceString(line, sizeof(line), "_mvm_", "_", false);
    }
    return IsAotVoiceFile(line) || (ReplaceString(line, sizeof(line), "criticaldeath", "crticialdeath", false) > 0 && IsAotVoiceFile(line));
}

bool FindAotRobotLine(const char[] sample, const char[] folder, const char[] mark, char line[PLATFORM_MAX_PATH])
{
    int vo = StrContains(sample, "vo/", false);
    int name = FindCharInString(sample, '/', true) + 1;
    int split = FindCharInString(sample[name], '_');
    if (vo == -1 || split == -1)
    {
        return false;
    }
    // The part between "vo/" and the class (such as "taunts/"), then the class.
    char path[PLATFORM_MAX_PATH];
    strcopy(path, sizeof(path), sample[vo + 3]);
    path[name - vo - 3 + split] = '\0';
    FormatEx(line, sizeof(line), "vo/mvm/%s/%s%s%s", folder, path, mark, sample[name + split + 1]);
    return IsAotVoiceFile(line);
}

bool IsAotVoiceFile(const char[] sample)
{
    int vo = StrContains(sample, "vo/", false);
    char path[PLATFORM_MAX_PATH];
    FormatEx(path, sizeof(path), "sound/%s", sample[vo == -1 ? 0 : vo]);
    return FileExists(path, true);
}
