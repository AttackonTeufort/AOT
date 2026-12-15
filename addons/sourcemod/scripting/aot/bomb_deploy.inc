// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BOMB_DEPLOY_INCLUDED
    #endinput
#endif
#define _AOT_BOMB_DEPLOY_INCLUDED

// AOT: a human on BLU who brings the bomb (or RED's intel) into a capture
// zone deploys it, as a robot does. In Mann vs. Machine the zone never
// captures by touch (CCaptureZone::ShimTouch in Valve's
// func_capture_zone.cpp): only a bot captures, at the end of its deploy
// (CTFBotMvMDeployBomb, tf_bot_mvm_deploy_bomb.cpp). Here a human goes
// through the same steps: tf_deploying_bomb_delay_time, the
// "primary_deploybomb" animation with MVM.DeployBombSmall or Giant and the
// announcer's warning (bomb_deploy_copy.inc), tf_deploying_bomb_time, then
// the zone's own capture and Announcer.MVM_Robots_Planted
// (bomb_capture.inc). Moved more than 20 units, out of the zone, dead or
// without the flag, the deploy stops and everything is put back. Robots keep
// their own deploy: nothing here touches a bot.
// Included from aot.sp.

#define AOT_DEPLOY_NONE 0
// Touched the zone; the deploy starts on the next frame.
#define AOT_DEPLOY_STARTING 1
#define AOT_DEPLOY_DELAY 2
#define AOT_DEPLOY_ANIMATING 3
// The animation is done; the zone captures at the next touch.
#define AOT_DEPLOY_CAPTURING 4
// The zone took the flag; the deploy ends on the next frame.
#define AOT_DEPLOY_CAPTURED 5
#define AOT_DEPLOY_THINK 0.1
// A robot that is moved this far gives up its deploy.
#define AOT_DEPLOY_MOVED_RANGE 20.0
// TF2 plays the deploy warning at most this often (PlayThrottledAlert).
#define AOT_DEPLOY_ALERT_GAP 5.0
// The default of TF2's development-only tf_deploying_bomb_time, for a server
// that hides the cvar.
#define AOT_DEPLOY_DEFAULT_TIME 1.9

int g_AotDeployState[MAXPLAYERS + 1];
int g_AotDeployZone[MAXPLAYERS + 1] = {INVALID_ENT_REFERENCE, ...};
int g_AotDeployFlag[MAXPLAYERS + 1] = {INVALID_ENT_REFERENCE, ...};
float g_AotDeployAnchor[MAXPLAYERS + 1][3];
float g_AotDeployAt[MAXPLAYERS + 1];
float g_AotDeployStartedAt[MAXPLAYERS + 1];
float g_NextAotDeployAlertAt;
ConVar g_CvarAotDeployDelay;
ConVar g_CvarAotDeployTime;

#include "robot_sounds.inc"

void InitAotBombDeploy()
{
    g_CvarAotDeployDelay = FindConVar("tf_deploying_bomb_delay_time");
    g_CvarAotDeployTime = FindConVar("tf_deploying_bomb_time");
    HookEvent("teamplay_round_start", OnAotDeployRoundStart, EventHookMode_PostNoCopy);
    HookEvent("player_death", OnAotDeployDeath);
    AddCommandListener(OnAotDeployTaunt, "taunt");
    AddCommandListener(OnAotDeployTaunt, "+taunt");
    InitAotBombCapture();
    CreateTimer(AOT_DEPLOY_THINK, Timer_AotDeploys, _, TIMER_REPEAT);
}

// Each map, once the configs have run.
void StartAotBombDeploy()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        g_AotDeployState[client] = AOT_DEPLOY_NONE;
        ForgetAotDeployCopy(client);
    }
    g_NextAotDeployAlertAt = 0.0;
    PrecacheScriptSound("MVM.DeployBombSmall");
    PrecacheScriptSound("MVM.DeployBombGiant");
    PrecacheAotRobotModels();
    PrecacheAotRobotSounds();
    StartAotBombCapture();
}

public void OnAotDeployRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    CancelAotDeploys("round_start");
}

public void OnAotDeployDeath(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (IsAotClient(client))
    {
        CancelAotDeploy(client, "death");
    }
}

bool IsAotDeployingBomb(int client)
{
    return g_AotDeployState[client] != AOT_DEPLOY_NONE;
}

// ---- The zones -----------------------------------------------------------------

// Every capture zone as it is made (modes.inc), on the map and after a
// restart.
void HandleAotCaptureZoneEntity(int entity, const char[] classname)
{
    if (StrEqual(classname, "func_capturezone"))
    {
        SDKHook(entity, SDKHook_Touch, OnAotZoneTouch);
        SDKHook(entity, SDKHook_TouchPost, OnAotCaptureTouchPost);
        SDKHook(entity, SDKHook_EndTouch, OnAotZoneEndTouch);
    }
}

// The middle of a capture zone's box.
void GetAotZoneCenter(int zone, float center[3])
{
    float mins[3];
    float maxs[3];
    GetEntPropVector(zone, Prop_Data, "m_vecAbsOrigin", center);
    GetEntPropVector(zone, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(zone, Prop_Send, "m_vecMaxs", maxs);
    for (int axis = 0; axis < 3; axis++)
    {
        center[axis] += (mins[axis] + maxs[axis]) * 0.5;
    }
}

// The zone takes this carrier: the zone is on, and is BLU's or nobody's, as
// the zone's own touch checks.
bool CanAotDeployIn(int client, int zone)
{
    if (!IsAotAttackingHuman(client) || !IsPlayerAlive(client) || !IsAotWaveRunning() || GetAotCarriedGoalFlag(client) == -1)
    {
        return false;
    }
    int team = GetEntProp(zone, Prop_Send, "m_iTeamNum");
    return GetEntProp(zone, Prop_Send, "m_bDisabled") == 0 && (team == 0 || team == GetClientTeam(client));
}

public Action OnAotZoneTouch(int zone, int other)
{
    if (!IsAotClient(other) || TakeAotCaptureTouch(zone, other))
    {
        return Plugin_Continue;
    }
    if (g_AotDeployState[other] == AOT_DEPLOY_NONE && CanAotDeployIn(other, zone))
    {
        // Like a robot's contact with the zone. The deploy makes entities,
        // so it starts outside the touch.
        g_AotDeployState[other] = AOT_DEPLOY_STARTING;
        g_AotDeployZone[other] = EntIndexToEntRef(zone);
        DataPack pack = new DataPack();
        pack.WriteCell(GetClientUserId(other));
        pack.WriteCell(EntIndexToEntRef(zone));
        RequestFrame(Frame_AotStartDeploy, pack);
    }
    return Plugin_Continue;
}

public void OnAotZoneEndTouch(int zone, int other)
{
    if (IsAotClient(other) && g_AotDeployState[other] != AOT_DEPLOY_NONE && EntRefToEntIndex(g_AotDeployZone[other]) == zone)
    {
        CancelAotDeploy(other, "left_zone");
    }
}

// ---- Starting ------------------------------------------------------------------

public void Frame_AotStartDeploy(DataPack pack)
{
    pack.Reset();
    int client = GetClientOfUserId(pack.ReadCell());
    int zone = EntRefToEntIndex(pack.ReadCell());
    delete pack;
    if (client == 0 || g_AotDeployState[client] != AOT_DEPLOY_STARTING)
    {
        return;
    }
    if (zone == INVALID_ENT_REFERENCE || !CanAotDeployIn(client, zone))
    {
        g_AotDeployState[client] = AOT_DEPLOY_NONE;
        return;
    }
    int flag = GetAotCarriedGoalFlag(client);
    float now = GetGameTime();
    g_AotDeployFlag[client] = EntIndexToEntRef(flag);
    g_AotDeployStartedAt[client] = now;
    g_AotDeployAt[client] = now + GetAotDeployCvar(g_CvarAotDeployDelay, 0.0);
    g_AotDeployState[client] = AOT_DEPLOY_DELAY;
    // Stopped where it stands, as the robot's locomotion is.
    GetClientAbsOrigin(client, g_AotDeployAnchor[client]);
    TeleportEntity(client, NULL_VECTOR, NULL_VECTOR, view_as<float>({0.0, 0.0, 0.0}));
    TF2_RemoveCondition(client, TFCond_Taunting);
    LockAotDeployer(client, true);
    AotTrace("deploy_start", "client=%d zone=%d flag=%d giant=%d", client, zone, flag, IsAotGiant(client));
}

float GetAotDeployCvar(ConVar cvar, float fallback)
{
    return cvar == null ? fallback : cvar.FloatValue;
}

// A deploying robot does not walk, jump or fight, and a giant cannot be
// pushed up into the air. Movement and jumps go by attribute (as in
// PopExtensionsPlus), attacks and weapon switches by the player's own
// next-attack time and a hook. A push still moves the player, as it moves
// a robot, and ends the deploy.
void LockAotDeployer(int client, bool lock)
{
    if (lock)
    {
        SetAotSavedAttribute(client, "move speed bonus", 0.00001);
        SetAotSavedAttribute(client, "no_jump", 1.0);
        if (IsAotGiant(client))
        {
            SetAotSavedAttribute(client, "airblast vertical vulnerability multiplier", 0.0);
        }
        SetEntPropFloat(client, Prop_Send, "m_flNextAttack", GetGameTime() + 3600.0);
        SDKHook(client, SDKHook_WeaponCanSwitchTo, OnAotDeployerSwitch);
        return;
    }
    RestoreAotSavedAttribute(client, "move speed bonus");
    RestoreAotSavedAttribute(client, "no_jump");
    RestoreAotSavedAttribute(client, "airblast vertical vulnerability multiplier");
    SetEntPropFloat(client, Prop_Send, "m_flNextAttack", GetGameTime());
    SDKUnhook(client, SDKHook_WeaponCanSwitchTo, OnAotDeployerSwitch);
}

public Action OnAotDeployerSwitch(int client, int weapon)
{
    return Plugin_Handled;
}

// A taunt would play on the hidden player, not on the copy.
public Action OnAotDeployTaunt(int client, const char[] command, int argc)
{
    return IsAotClient(client) && g_AotDeployState[client] != AOT_DEPLOY_NONE ? Plugin_Handled : Plugin_Continue;
}

// ---- Each step -----------------------------------------------------------------

public Action Timer_AotDeploys(Handle timer)
{
    GuardAotCaptureMode();
    for (int client = 1; client <= MaxClients; client++)
    {
        int state = g_AotDeployState[client];
        if (state >= AOT_DEPLOY_DELAY && state <= AOT_DEPLOY_CAPTURING)
        {
            UpdateAotDeploy(client, state);
        }
    }
    return Plugin_Continue;
}

void UpdateAotDeploy(int client, int state)
{
    char reason[16];
    if (!IsAotDeployStillOn(client, reason, sizeof(reason)))
    {
        CancelAotDeploy(client, reason);
        return;
    }
    if (GetGameTime() < g_AotDeployAt[client])
    {
        return;
    }
    switch (state)
    {
        case AOT_DEPLOY_DELAY: BeginAotDeployAnimation(client);
        case AOT_DEPLOY_ANIMATING: StartAotCapture(client);
        case AOT_DEPLOY_CAPTURING: CancelAotDeploy(client, "no_touch");
    }
}

// Why the deploy cannot go on, or true when it can.
bool IsAotDeployStillOn(int client, char[] reason, int maxlen)
{
    int zone = EntRefToEntIndex(g_AotDeployZone[client]);
    int flag = EntRefToEntIndex(g_AotDeployFlag[client]);
    float origin[3];
    if (!IsAotAttackingHuman(client) || !IsPlayerAlive(client))
    {
        strcopy(reason, maxlen, "death");
    }
    else if (flag == INVALID_ENT_REFERENCE || GetEntPropEnt(client, Prop_Send, "m_hItem") != flag)
    {
        strcopy(reason, maxlen, "lost_flag");
    }
    else if (zone == INVALID_ENT_REFERENCE || GetEntProp(zone, Prop_Send, "m_bDisabled") != 0)
    {
        strcopy(reason, maxlen, "zone_off");
    }
    else if (!IsAotWaveRunning())
    {
        strcopy(reason, maxlen, "wave");
    }
    else
    {
        GetClientAbsOrigin(client, origin);
        if (GetVectorDistance(origin, g_AotDeployAnchor[client]) <= AOT_DEPLOY_MOVED_RANGE)
        {
            return true;
        }
        strcopy(reason, maxlen, "pushed");
    }
    return false;
}

void BeginAotDeployAnimation(int client)
{
    float now = GetGameTime();
    g_AotDeployState[client] = AOT_DEPLOY_ANIMATING;
    g_AotDeployAt[client] = now + GetAotDeployCvar(g_CvarAotDeployTime, AOT_DEPLOY_DEFAULT_TIME);
    ShowAotDeployCopy(client, EntRefToEntIndex(g_AotDeployFlag[client]), EntRefToEntIndex(g_AotDeployZone[client]));
    char sound[32];
    GetAotDeploySound(client, sound, sizeof(sound));
    EmitGameSoundToAll(sound, client);
    if (now >= g_NextAotDeployAlertAt)
    {
        g_NextAotDeployAlertAt = now + AOT_DEPLOY_ALERT_GAP;
        BroadcastAotSound("Announcer.MVM_Bomb_Alert_Deploying");
    }
    AotTrace("deploy_animate", "client=%d after=%.2f sound=%s", client, now - g_AotDeployStartedAt[client], sound);
}

void GetAotDeploySound(int client, char[] sound, int maxlen)
{
    strcopy(sound, maxlen, IsAotGiant(client) ? "MVM.DeployBombGiant" : "MVM.DeployBombSmall");
}

// ---- Ending ------------------------------------------------------------------------

// Back to the player as they were: shown, their camera, the flag in their
// hands if they still have it, free to move and fight.
void EndAotDeploy(int client)
{
    int state = g_AotDeployState[client];
    g_AotDeployState[client] = AOT_DEPLOY_NONE;
    ForgetAotCapture(client);
    bool inGame = IsClientInGame(client);
    EndAotDeployCopy(client, EntRefToEntIndex(g_AotDeployFlag[client]));
    if (inGame && state >= AOT_DEPLOY_DELAY)
    {
        LockAotDeployer(client, false);
    }
}

void CancelAotDeploy(int client, const char[] reason)
{
    int state = g_AotDeployState[client];
    if (state == AOT_DEPLOY_NONE)
    {
        return;
    }
    if (state >= AOT_DEPLOY_ANIMATING && state <= AOT_DEPLOY_CAPTURING && IsClientInGame(client))
    {
        // The deploy sound stops with the deploy.
        char sound[32];
        GetAotDeploySound(client, sound, sizeof(sound));
        EmitGameSoundToAll(sound, client, SND_STOP);
    }
    EndAotDeploy(client);
    AotTrace("deploy_cancel", "client=%d state=%d reason=%s after=%.2f", client, state, reason, GetGameTime() - g_AotDeployStartedAt[client]);
}

void CancelAotDeploys(const char[] reason)
{
    for (int client = 1; client <= MaxClients; client++)
    {
        CancelAotDeploy(client, reason);
    }
}
