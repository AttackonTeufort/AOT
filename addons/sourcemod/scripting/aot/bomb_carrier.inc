// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BOMB_CARRIER_INCLUDED
    #endinput
#endif
#define _AOT_BOMB_CARRIER_INCLUDED

// AOT: a human on BLU who carries the bomb (or RED's intel on an AOT CTF
// map) grows stronger the longer they hold it, as a robot does. TF2 runs
// this for bots only (CTFBotDeliverFlag::UpgradeOverTime in Valve's
// tf_bot_deliver_flag.cpp): a human carrier stays at level 0 and RED's HUD
// shows no bomb level. Here a human gets the same three levels on the same
// tf_mvm_bot_flag_carrier_interval_to_* timers, with the same buffs, sounds,
// voice lines, particles and HUD values. TF2 already treats a human on BLU
// like a robot in the rest: the slower walk with the flag
// (tf_mvm_bot_flag_carrier_movement_penalty applies to any invader who is
// not a giant), and no cloak, disguise or Bonk while carrying.
//
// Two choices differ from the bots, on purpose. A robot taunts at every new
// level; a human is not made to taunt, as that would take their controls
// for two seconds in the middle of a fight. And a robot keeps its regen and
// crits after it drops the bomb (it never gives them back); a human loses
// them with the bomb, so carrying stays the reason for the buffs.
// Included from aot.sp.

// Not carrying.
#define AOT_CARRIER_NONE -1
// A giant never upgrades; the HUD shows the highest threat with no timer.
#define AOT_CARRIER_GIANT 4
#define AOT_CARRIER_MAX_LEVEL 3
// The carrier check runs this often: as fine as the bots' own update.
#define AOT_CARRIER_THINK 0.1
// The defense buff a carrier gives from level 1, as the bots do it.
#define AOT_CARRIER_BUFF_RADIUS 450.0
#define AOT_CARRIER_BUFF_PULSE 1.0
#define AOT_CARRIER_BUFF_TIME 1.2

int g_AotCarrierLevel[MAXPLAYERS + 1] = {AOT_CARRIER_NONE, ...};
int g_AotCarrierFlag[MAXPLAYERS + 1] = {INVALID_ENT_REFERENCE, ...};
float g_AotCarrierUpgradeAt[MAXPLAYERS + 1];
float g_AotCarrierPulseAt[MAXPLAYERS + 1];
// A bomb was dropped, captured or sent home: the HUD is empty, also when
// another human still carries one.
bool g_AotCarrierHudLost;
// TF2's own cvars, read at each use so a server's changes count.
ConVar g_CvarAotCarrierInterval[AOT_CARRIER_MAX_LEVEL];
ConVar g_CvarAotCarrierRegen;

void InitAotBombCarriers()
{
    g_CvarAotCarrierInterval[0] = FindConVar("tf_mvm_bot_flag_carrier_interval_to_1st_upgrade");
    g_CvarAotCarrierInterval[1] = FindConVar("tf_mvm_bot_flag_carrier_interval_to_2nd_upgrade");
    g_CvarAotCarrierInterval[2] = FindConVar("tf_mvm_bot_flag_carrier_interval_to_3rd_upgrade");
    g_CvarAotCarrierRegen = FindConVar("tf_mvm_bot_flag_carrier_health_regen");
    HookEvent("teamplay_flag_event", OnAotCarrierFlagEvent);
    HookEvent("player_death", OnAotCarrierDeath);
    HookEvent("teamplay_round_start", OnAotCarrierRoundStart, EventHookMode_PostNoCopy);
    CreateTimer(AOT_CARRIER_THINK, Timer_AotCarriers, _, TIMER_REPEAT);
}

// Each map, once the configs have run: the entities of the last map are gone.
void StartAotBombCarriers()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        g_AotCarrierLevel[client] = AOT_CARRIER_NONE;
        g_AotCarrierFlag[client] = INVALID_ENT_REFERENCE;
    }
}

// A round restart (a lost wave) sends every flag home.
public void OnAotCarrierRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    StopAotBombCarriers("round_start");
}

// ---- The HUD ---------------------------------------------------------------

// RED's HUD reads the bomb level and the upgrade timer from the objective
// resource; TF2 sets them for robot carriers only.
void SetAotBombHud(int level, float baseTime, float nextTime)
{
    int objective = GetAotObjectiveResource();
    if (objective == -1)
    {
        return;
    }
    SetEntProp(objective, Prop_Send, "m_nFlagCarrierUpgradeLevel", level);
    SetEntPropFloat(objective, Prop_Send, "m_flMvMBaseBombUpgradeTime", baseTime);
    SetEntPropFloat(objective, Prop_Send, "m_flMvMNextBombUpgradeTime", nextTime);
}

float GetAotCarrierInterval(int level)
{
    ConVar cvar = g_CvarAotCarrierInterval[level];
    return cvar == null ? 0.0 : cvar.FloatValue;
}

// The HUD shows the highest level a human still carries, with that carrier's
// own timer.
void ShowAotCarrierLeft()
{
    int carrier = -1;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotHumanCarrier(client) && (carrier == -1 || g_AotCarrierLevel[client] > g_AotCarrierLevel[carrier]))
        {
            carrier = client;
        }
    }
    if (carrier == -1)
    {
        return;
    }
    int level = g_AotCarrierLevel[carrier];
    if (level >= AOT_CARRIER_MAX_LEVEL)
    {
        SetAotBombHud(level, -1.0, -1.0);
        return;
    }
    float next = g_AotCarrierUpgradeAt[carrier];
    SetAotBombHud(level, next - GetAotCarrierInterval(level), next);
}

// ---- Carrying ----------------------------------------------------------------

bool IsAotHumanCarrier(int client)
{
    return g_AotCarrierLevel[client] != AOT_CARRIER_NONE;
}

public void OnAotCarrierFlagEvent(Event event, const char[] name, bool dontBroadcast)
{
    if (event.GetInt("eventtype") != AOT_FLAGEVENT_PICKUP)
    {
        g_AotCarrierHudLost = true;
    }
    int client = event.GetInt("player");
    if (!IsAotClient(client))
    {
        return;
    }
    switch (event.GetInt("eventtype"))
    {
        // TF2 resets the HUD level after this event, in the same pickup; the
        // carrier starts on the next frame, as the bot's carry behavior does.
        case AOT_FLAGEVENT_PICKUP:
        {
            NoteAotSizeBeforeFlag(client);
            RequestFrame(Frame_AotStartCarrier, GetClientUserId(client));
        }
        case AOT_FLAGEVENT_CAPTURE: StopAotBombCarrier(client, "capture");
        case AOT_FLAGEVENT_DROPPED: StopAotBombCarrier(client, "drop");
        default: return;
    }
    float at[3];
    GetClientAbsOrigin(client, at);
    AotTrace("flag_event", "type=%d client=%d robot=%d x=%.0f y=%.0f z=%.0f", event.GetInt("eventtype"), client, IsAotRobot(client), at[0], at[1], at[2]);
}

public void OnAotCarrierDeath(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (IsAotClient(client))
    {
        StopAotBombCarrier(client, "death");
    }
}

public void Frame_AotStartCarrier(int userid)
{
    int client = GetClientOfUserId(userid);
    if (!IsAotAttackingHuman(client) || !IsPlayerAlive(client) || !IsAotMvmGame() || IsAotHumanCarrier(client))
    {
        return;
    }
    int flag = GetAotCarriedGoalFlag(client);
    if (flag != -1)
    {
        StartAotBombCarrier(client, flag);
    }
}

void StartAotBombCarrier(int client, int flag)
{
    g_AotCarrierFlag[client] = AotEntRef(flag);
    g_AotCarrierPulseAt[client] = 0.0;
    float now = GetGameTime();
    if (IsAotGiant(client))
    {
        // Giants are tough already; RED sees the highest threat.
        g_AotCarrierLevel[client] = AOT_CARRIER_GIANT;
        SetAotBombHud(AOT_CARRIER_GIANT, -1.0, -1.0);
    }
    else
    {
        g_AotCarrierLevel[client] = 0;
        g_AotCarrierUpgradeAt[client] = now + GetAotCarrierInterval(0);
        SetAotBombHud(0, now, g_AotCarrierUpgradeAt[client]);
    }
    AotTrace("carrier_start", "client=%d flag=%d level=%d giant=%d next=%.1f", client, flag, g_AotCarrierLevel[client], IsAotGiant(client), g_AotCarrierLevel[client] == 0 ? g_AotCarrierUpgradeAt[client] - now : -1.0);
}

// Drop, death, capture, the end of a wave: the carrier's levels go.
void StopAotBombCarrier(int client, const char[] reason)
{
    int level = g_AotCarrierLevel[client];
    if (level == AOT_CARRIER_NONE)
    {
        return;
    }
    g_AotCarrierLevel[client] = AOT_CARRIER_NONE;
    g_AotCarrierFlag[client] = INVALID_ENT_REFERENCE;
    if (IsClientInGame(client))
    {
        if (level >= 2 && level <= AOT_CARRIER_MAX_LEVEL)
        {
            RestoreAotSavedAttribute(client, "health regen");
        }
        if (level == AOT_CARRIER_MAX_LEVEL)
        {
            TF2_RemoveCondition(client, TFCond_Kritzkrieged);
        }
    }
    // As TF2 does when the bomb is dropped, captured or sent home.
    SetAotBombHud(0, -1.0, -1.0);
    g_AotCarrierHudLost = true;
    AotTrace("carrier_stop", "client=%d level=%d reason=%s", client, level, reason);
}

void StopAotBombCarriers(const char[] reason)
{
    for (int client = 1; client <= MaxClients; client++)
    {
        StopAotBombCarrier(client, reason);
    }
}

public Action Timer_AotCarriers(Handle timer)
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotHumanCarrier(client))
        {
            continue;
        }
        int flag = EntRefToEntIndex(g_AotCarrierFlag[client]);
        if (!IsAotAttackingHuman(client) || !IsPlayerAlive(client) || flag == INVALID_ENT_REFERENCE || GetAotCarriedGoalFlag(client) != flag)
        {
            StopAotBombCarrier(client, "lost");
            continue;
        }
        // A robot's carry behavior is paused while it deploys: no pulses and
        // no level up until it is back on its feet. Once the wave is over
        // (the few seconds of a lost round before the reset) nothing grows.
        if (!IsAotDeployingBomb(client) && IsAotWaveRunning())
        {
            UpdateAotCarrier(client);
        }
    }
    if (g_AotCarrierHudLost)
    {
        g_AotCarrierHudLost = false;
        ShowAotCarrierLeft();
    }
    return Plugin_Continue;
}

void UpdateAotCarrier(int client)
{
    int level = g_AotCarrierLevel[client];
    if (level == AOT_CARRIER_GIANT)
    {
        return;
    }
    float now = GetGameTime();
    if (level < AOT_CARRIER_MAX_LEVEL && GetEntProp(client, Prop_Send, "m_iSpawnRoomTouchCount") > 0)
    {
        // The timer does not run in the spawn room. The bots look at their
        // nav area; TF2 counts a player's spawn room touches for everyone.
        g_AotCarrierUpgradeAt[client] = now + GetAotCarrierInterval(level);
        SetAotBombHud(level, now, g_AotCarrierUpgradeAt[client]);
    }
    if (level > 0 && now >= g_AotCarrierPulseAt[client])
    {
        g_AotCarrierPulseAt[client] = now + AOT_CARRIER_BUFF_PULSE;
        PulseAotCarrierBuff(client);
    }
    if (level < AOT_CARRIER_MAX_LEVEL && now >= g_AotCarrierUpgradeAt[client])
    {
        LevelUpAotCarrier(client);
    }
}

// The bots' own defense buff: not a banner, a pulse on every living teammate
// near the carrier, the carrier too.
void PulseAotCarrierBuff(int client)
{
    float origin[3];
    float other[3];
    GetClientAbsOrigin(client, origin);
    int team = GetClientTeam(client);
    for (int target = 1; target <= MaxClients; target++)
    {
        if (!IsClientInGame(target) || !IsPlayerAlive(target) || GetClientTeam(target) != team)
        {
            continue;
        }
        GetClientAbsOrigin(target, other);
        if (GetVectorDistance(origin, other) < AOT_CARRIER_BUFF_RADIUS)
        {
            TF2_AddCondition(target, TFCond_DefenseBuffNoCritBlock, AOT_CARRIER_BUFF_TIME);
        }
    }
}

void LevelUpAotCarrier(int client)
{
    int level = ++g_AotCarrierLevel[client];
    float now = GetGameTime();
    BroadcastAotSound("MVM.Warning");
    char concept[40];
    char particle[16];
    FormatEx(concept, sizeof(concept), "TLK_MVM_BOMB_CARRIER_UPGRADE%d", level);
    FormatEx(particle, sizeof(particle), "mvm_levelup%d", level);
    if (level < AOT_CARRIER_MAX_LEVEL)
    {
        g_AotCarrierUpgradeAt[client] = now + GetAotCarrierInterval(level);
        SetAotBombHud(level, now, g_AotCarrierUpgradeAt[client]);
    }
    else
    {
        SetAotBombHud(level, -1.0, -1.0);
    }
    if (level == 2)
    {
        float regen = g_CvarAotCarrierRegen == null ? 0.0 : g_CvarAotCarrierRegen.FloatValue;
        SetAotSavedAttribute(client, "health regen", regen);
    }
    else if (level == AOT_CARRIER_MAX_LEVEL)
    {
        TF2_AddCondition(client, TFCond_Kritzkrieged, TFCondDuration_Infinite);
    }
    AotDefendersSpeak(concept);
    DispatchAotParticle(client, particle, "head");
    AotTrace("carrier_level", "client=%d level=%d next=%.1f", client, level, level < AOT_CARRIER_MAX_LEVEL ? g_AotCarrierUpgradeAt[client] - now : -1.0);
}
