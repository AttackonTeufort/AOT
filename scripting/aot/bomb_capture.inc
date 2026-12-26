// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BOMB_CAPTURE_INCLUDED
    #endinput
#endif
#define _AOT_BOMB_CAPTURE_INCLUDED

// AOT: the end of a BLU human's deploy (bomb_deploy.inc), the capture. It is
// TF2's own: for the moment of one touch of the zone, Mann vs. Machine is
// off, so the zone captures as on a CTF map (CCaptureZone::ShimTouch, then
// CCaptureZone::Capture in Valve's func_capture_zone.cpp). That runs
// everything a robot's capture runs: the flag's capture (sounds, scores,
// teamplay_flag_event, the flag sent home), the zone's OnCapture and
// OnCapTeam2 outputs that start an mvm_ map's own hatch sequence, and
// ctf_flag_captured. Two parts of the flag's capture read the mode
// (CCaptureFlag::Capture in entity_capture_flag.cpp); they are made as in
// Mann vs. Machine here: RED's line for a lost bomb (OnAotCaptureSound) and
// RED's money for a captured intel (PayAotCaptureReward). Then
// AotAttackersReachedObjective (outcome.inc) decides what the capture means.
// Included from aot.sp.

// TF2's money for a captured objective (TF_CURRENCY_CAPTURED_OBJECTIVE).
#define AOT_CAPTURE_REWARD 100
// The longest wait for the zone's touch after the animation.
#define AOT_CAPTURE_WAIT 0.5

// The deploy whose capture runs in the zone's touch, and whether the mode is
// switched off for it right now.
int g_AotCaptureClient = -1;
bool g_AotCaptureModeOff;
// The flag's Attack/Defend capture line, held back to be played as the Mann
// vs. Machine one.
int g_AotCaptureSoundClients[MAXPLAYERS];
int g_AotCaptureSoundCount;
bool g_AotCaptureLineHeld;
// The line's file: the engine reports some game sounds by file only.
char g_AotCaptureAdSample[PLATFORM_MAX_PATH];

void InitAotBombCapture()
{
    AddNormalSoundHook(OnAotCaptureSound);
}

// Each map, once the configs have run.
void StartAotBombCapture()
{
    g_AotCaptureClient = -1;
    g_AotCaptureModeOff = false;
    PrecacheScriptSound("MVM.AttackDefend.EnemyCaptured");
    int channel;
    int level;
    int pitch;
    float volume;
    if (!GetGameSoundParams("AttackDefend.EnemyCaptured", channel, level, volume, pitch, g_AotCaptureAdSample, sizeof(g_AotCaptureAdSample)))
    {
        g_AotCaptureAdSample[0] = '\0';
    }
}

// The animation is done: the zone captures at its next touch of this player
// (every frame while they stand in it).
void StartAotCapture(int client)
{
    g_AotDeployState[client] = AOT_DEPLOY_CAPTURING;
    g_AotDeployAt[client] = GetGameTime() + AOT_CAPTURE_WAIT;
    g_AotCaptureClient = client;
}

void ForgetAotCapture(int client)
{
    if (g_AotCaptureClient == client)
    {
        g_AotCaptureClient = -1;
    }
}

// Before the zone's own touch: true when this touch is the capture.
bool TakeAotCaptureTouch(int zone, int other)
{
    if (other != g_AotCaptureClient || EntRefToEntIndex(g_AotDeployZone[other]) != zone)
    {
        return false;
    }
    if (IsAotMvmGame())
    {
        g_AotCaptureModeOff = true;
        g_AotCaptureSoundCount = 0;
        g_AotCaptureLineHeld = false;
        GameRules_SetProp("m_bPlayingMannVsMachine", 0);
    }
    return true;
}

// After the zone's own touch: the mode is back at once.
public void OnAotCaptureTouchPost(int zone, int other)
{
    if (!g_AotCaptureModeOff || other != g_AotCaptureClient)
    {
        return;
    }
    GameRules_SetProp("m_bPlayingMannVsMachine", 1);
    g_AotCaptureModeOff = false;
    g_AotCaptureClient = -1;
    int flag = EntRefToEntIndex(g_AotDeployFlag[other]);
    if (g_AotCaptureSoundCount > 0 && flag != INVALID_ENT_REFERENCE)
    {
        EmitGameSound(g_AotCaptureSoundClients, g_AotCaptureSoundCount, "MVM.AttackDefend.EnemyCaptured", flag);
    }
    // Did the zone take the flag? The rest runs outside the touch.
    bool captured = flag == INVALID_ENT_REFERENCE || GetEntPropEnt(other, Prop_Send, "m_hItem") != flag;
    if (captured)
    {
        g_AotDeployState[other] = AOT_DEPLOY_CAPTURED;
    }
    AotTrace("capture_touch", "client=%d captured=%d ad_line_held=%d listeners=%d", other, captured, g_AotCaptureLineHeld, g_AotCaptureSoundCount);
    RequestFrame(Frame_AotFinishDeploy, GetClientUserId(other));
}

// Never left off past a touch; the deploy tick only guards it.
void GuardAotCaptureMode()
{
    if (g_AotCaptureModeOff)
    {
        GameRules_SetProp("m_bPlayingMannVsMachine", 1);
        g_AotCaptureModeOff = false;
    }
}

public void Frame_AotFinishDeploy(int userid)
{
    int client = GetClientOfUserId(userid);
    if (client == 0)
    {
        return;
    }
    if (g_AotDeployState[client] == AOT_DEPLOY_CAPTURING)
    {
        // The zone's touch ran and kept the flag (a rule of the map's).
        CancelAotDeploy(client, "refused");
        return;
    }
    if (g_AotDeployState[client] != AOT_DEPLOY_CAPTURED)
    {
        return;
    }
    int zone = EntRefToEntIndex(g_AotDeployZone[client]);
    int flag = EntRefToEntIndex(g_AotDeployFlag[client]);
    bool intel = flag != INVALID_ENT_REFERENCE && IsAotRedIntel(flag);
    float took = GetGameTime() - g_AotDeployStartedAt[client];
    EndAotDeploy(client);
    if (intel)
    {
        PayAotCaptureReward();
    }
    BroadcastAotSound("Announcer.MVM_Robots_Planted");
    AotTrace("deploy_done", "client=%d zone=%d objective=%s took=%.2f", client, zone, intel ? "flag" : "bomb", took);
    AotAttackersReachedObjective(client, zone == INVALID_ENT_REFERENCE ? -1 : zone, intel ? "flag" : "bomb");
}

// With the mode off for the capture, the bomb's capture line to RED is the
// one of normal Attack/Defend maps. It is held back here and played as the
// Mann vs. Machine line once the mode is back (OnAotCaptureTouchPost).
public Action OnAotCaptureSound(int clients[MAXPLAYERS], int &numClients, char sample[PLATFORM_MAX_PATH], int &entity, int &channel, float &volume, int &level, int &pitch, int &flags, char soundEntry[PLATFORM_MAX_PATH], int &seed)
{
    if (!g_AotCaptureModeOff)
    {
        return Plugin_Continue;
    }
    if (!StrEqual(soundEntry, "AttackDefend.EnemyCaptured", false) && (g_AotCaptureAdSample[0] == '\0' || StrContains(sample, g_AotCaptureAdSample, false) == -1))
    {
        return Plugin_Continue;
    }
    for (int index = 0; index < numClients && g_AotCaptureSoundCount < MAXPLAYERS; index++)
    {
        g_AotCaptureSoundClients[g_AotCaptureSoundCount++] = clients[index];
    }
    g_AotCaptureLineHeld = true;
    return Plugin_Stop;
}

// A robot's capture of RED's intel pays every RED player, in Mann vs.
// Machine only (CTFGameRules::DistributeCurrencyAmount); the capture ran
// with the mode off, so the money is paid here.
void PayAotCaptureReward()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && GetClientTeam(client) == GetAotDefendTeam())
        {
            // Capped like every other payout: TF2 shows at most AOT_MAX_CURRENCY.
            int before = GetEntProp(client, Prop_Send, "m_nCurrency");
            int currency = before + AOT_CAPTURE_REWARD;
            SetEntProp(client, Prop_Send, "m_nCurrency", currency > AOT_MAX_CURRENCY ? AOT_MAX_CURRENCY : currency);
            // Who got how much and why, for a host plugin's log (aot_trace).
            AotTrace("aot_capture_reward", "client=%d money=%d now=%d", client, before, GetEntProp(client, Prop_Send, "m_nCurrency"));
        }
    }
}
