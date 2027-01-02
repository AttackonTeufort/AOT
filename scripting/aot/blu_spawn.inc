// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_SPAWN_INCLUDED
    #endinput
#endif
#define _AOT_BLU_SPAWN_INCLUDED

// AOT: a BLU human's life between its spawn and the fight.
//   - Respawn: TF2 brings dead BLU players back on BLU's respawn wave
//     (CheckRespawnWaves runs for every team), mp_respawnwavetime (10 s)
//     unless a map sets BLU's own. A wave comes every so many seconds, so a
//     human who dies just after one waits nearly two, and a human who joins
//     BLU with the class it already had gets no spawn from its class pick
//     (CTFPlayer::HandleCommand_JoinClass, "joining the same class"). AOT
//     sets BLU's wave to aot_blu_respawn_time on Mann vs. Machine maps, which
//     the death screen counts down, and on its tick respawns a dead BLU human
//     with a class that many seconds after its death, or at once after a
//     move to BLU. Robots use neither: TF2 spawns them from the mission.
//     With the humans attacking as BLU (blu_attack.inc) the map's own respawn
//     times count instead, as in a normal match: aot_blu_respawn_time -1 (the
//     default) leaves BLU's wave to the map, which changes it along the way,
//     and AOT only helps a human TF2 forgot.
//   - Spawn protection: robots leaving their spawn are invulnerable
//     (CTFBotMainAction::Update adds TF_COND_INVULNERABLE_HIDE_UNLESS_DAMAGED
//     in a spawn room nav area). A BLU human inside a BLU respawn room is
//     invulnerable the same way and cannot attack, so nobody fights out of
//     a room the other team cannot enter. "Inside" is what TF2 means by it
//     (PointInRespawnRoom): touching the room.
//   - With the robots (mixed mode) every BLU human respawns when a wave
//     begins and when it ends, so nobody waits out the setup on an objective.
//   - Attacking, a wave keeps the attackers' ground: when a wave begins or ends, only a
//     dead BLU human respawns (at the spawn TF2 picks, the forward one of the
//     cart's checkpoint), and a living one stays where it stands with its
//     health and loadout, as in a normal match between checkpoints. A living
//     human inside the robots' spawn room is the one exception: it is sent
//     back to its own spawn.
//   - Reversed (robot_team.inc), BLU's humans defend, as RED's do: no spawn
//     protection (the room still opens the upgrade station) and no respawn
//     when a wave begins, so the setup they built stays. They still respawn
//     when a wave ends. TF2's own kill of every BLU player once a wave's last
//     robots are out does not reach them (wave_end.inc).
// Included from aot.sp.

// BLU's respawn wave in seconds where the map's own does not count.
#define AOT_BLU_RESPAWN_TIME 5.0
// TF2's respawn wave for a dead human is this late: AOT respawns the human.
#define AOT_BLU_RESPAWN_LATE 3.0

ConVar g_CvarAotBluRespawnTime;
// Protected in BLU's spawn right now.
bool g_AotBluSpawnProtected[MAXPLAYERS + 1];
// The human's death on BLU; 0 when it has not died there since its last
// spawn (it came to BLU dead, from RED or spectator).
float g_AotBluDiedAt[MAXPLAYERS + 1];

void InitAotBluSpawn()
{
    g_CvarAotBluRespawnTime = CreateConVar("aot_blu_respawn_time", "-1", "Seconds of BLU's respawn wave with humans on BLU. -1: the map's own while they attack, 5 in every other mode", _, true, -1.0);
    g_CvarAotBluRespawnTime.AddChangeHook(OnAotBluRespawnTimeChanged);
    HookEvent("teamplay_round_start", OnAotBluSpawnRoundStart, EventHookMode_PostNoCopy);
    HookEvent("mvm_begin_wave", OnAotBluWaveBegin, EventHookMode_PostNoCopy);
    HookEvent("player_death", OnAotBluSpawnDeath);
}

void StartAotBluSpawn()
{
    ApplyAotBluRespawnTime();
}

public void OnAotBluRespawnTimeChanged(ConVar convar, const char[] oldValue, const char[] newValue)
{
    ApplyAotBluRespawnTime();
}

// TF2 makes its rules entity's respawn times new with every round.
public void OnAotBluSpawnRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    ApplyAotBluRespawnTime();
}

void ApplyAotBluRespawnTime()
{
    int rules = FindEntityByClassname(-1, "tf_gamerules");
    if (rules == -1 || !IsAotMvmGame())
    {
        return;
    }
    if (IsAotMapRespawnTime())
    {
        AotTrace("blu_respawn_time", "seconds=%.1f source=map", GetAotBluWaveTime());
        return;
    }
    SetVariantFloat(GetAotBluRespawnTime());
    AcceptEntityInput(rules, "SetBlueTeamRespawnWaveTime");
    AotTrace("blu_respawn_time", "seconds=%.1f source=aot", GetAotBluRespawnTime());
}

// BLU's respawn wave is the map's: the humans attack, on a normal map.
bool IsAotMapRespawnTime()
{
    return g_CvarAotBluRespawnTime.FloatValue < 0.0 && IsAotBluAttack() && AreAotMapRulesWanted();
}

float GetAotBluRespawnTime()
{
    float seconds = g_CvarAotBluRespawnTime.FloatValue;
    return seconds < 0.0 ? AOT_BLU_RESPAWN_TIME : seconds;
}

// TF2's time between BLU's respawn waves now: the map's, or mp_respawnwavetime
// when it sets none.
float GetAotBluWaveTime()
{
    float seconds = GameRules_GetPropFloat("m_TeamRespawnWaveTimes", view_as<int>(TFTeam_Blue));
    if (seconds < 0.0)
    {
        ConVar waves = FindConVar("mp_respawnwavetime");
        seconds = waves != null ? waves.FloatValue : AOT_BLU_RESPAWN_TIME;
    }
    return seconds;
}

// How long a dead BLU human waits for AOT. On the map's own times TF2's wave
// comes first, at most two waves after the death.
float GetAotBluRespawnWait()
{
    return IsAotMapRespawnTime() ? GetAotBluWaveTime() * 2.0 + AOT_BLU_RESPAWN_LATE : GetAotBluRespawnTime();
}

// A Dead Ringer's fake death is no death.
#define AOT_DEATHFLAG_FEIGN 32

public void OnAotBluSpawnDeath(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (IsAotBluHuman(client) && IsAotMvmGame() && (event.GetInt("death_flags") & AOT_DEATHFLAG_FEIGN) == 0)
    {
        g_AotBluDiedAt[client] = GetGameTime();
    }
}

// On the tick: a dead BLU human whose wait is over. Not while a round is
// won (TF2 resets the round next) or the game is over.
void RespawnAotDeadBluHumans()
{
    RoundState state = GameRules_GetRoundState();
    if (state != RoundState_RoundRunning && state != RoundState_BetweenRounds)
    {
        return;
    }
    float now = GetGameTime();
    float wait = GetAotBluRespawnWait();
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotBluHuman(client) || IsPlayerAlive(client) || TF2_GetPlayerClass(client) == TFClass_Unknown)
        {
            continue;
        }
        // Game time starts again with every map: a death from before counts
        // as none.
        bool died = g_AotBluDiedAt[client] > 0.0 && g_AotBluDiedAt[client] <= now;
        float dead = died ? now - g_AotBluDiedAt[client] : 0.0;
        if (died && dead < wait)
        {
            continue;
        }
        TF2_RespawnPlayer(client);
        AotTrace("blu_respawn", "client=%d after=%.1f why=%s", client, dead, died ? "death" : "joined");
    }
}

// ---- Waves --------------------------------------------------------------------

public void OnAotBluWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    if (!IsAotReversed())
    {
        RespawnAotBluHumans("wave_begin");
    }
}

// A won wave leaves BLU humans where they stood; a lost one restarts the
// round, which moves them anyway (teams.inc).
void OnAotBluSpawnWaveEnd(const char[] eventName)
{
    if (StrEqual(eventName, "mvm_wave_complete"))
    {
        RespawnAotBluHumans("wave_end");
    }
}

// Attacking, the dead come back and a living human in the robots' spawn room
// goes home, and so does one in a BLU room out of use as the wave begins
// (IsAotInIdleBluRoom, blu_free.inc); everybody else keeps its place. With the
// robots (mixed mode) every BLU human starts from the spawn, as the robots do.
void RespawnAotBluHumans(const char[] why)
{
    int dead;
    int moved;
    int stayed;
    bool attack = IsAotBluAttack();
    bool begin = StrEqual(why, "wave_begin");
    int robots = GetAotDefendTeam();
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotBluHuman(client) || TF2_GetPlayerClass(client) == TFClass_Unknown)
        {
            continue;
        }
        if (!IsPlayerAlive(client))
        {
            dead++;
        }
        else if (!attack || IsAotInSpawnRoomOf(client, robots) || (begin && IsAotInIdleBluRoom(client)))
        {
            moved++;
        }
        else
        {
            stayed++;
            continue;
        }
        TF2_RespawnPlayer(client);
    }
    if (dead + moved + stayed > 0)
    {
        LogMessage("AOT: wave %d %s on %s: %d BLU humans keep their place, %d dead respawn, %d sent out of a spawn room that is not theirs now", GetAotWave(), begin ? "begins" : "ends", g_AotMap, stayed, dead, moved);
        AotTrace("blu_respawn_wave", "why=%s stayed=%d dead=%d moved=%d", why, stayed, dead, moved);
    }
}

// ---- The spawn room ------------------------------------------------------------

// A respawn room's touches say at once when a human walks in or out; the
// tick catches the rest (a respawn, a teleport).
void HandleAotBluSpawnEntity(int entity, const char[] classname)
{
    if (StrEqual(classname, "func_respawnroom"))
    {
        SDKHook(entity, SDKHook_StartTouchPost, OnAotRespawnRoomTouch);
        SDKHook(entity, SDKHook_EndTouchPost, OnAotRespawnRoomTouch);
    }
}

public void OnAotRespawnRoomTouch(int room, int other)
{
    if (IsAotClient(other))
    {
        UpdateAotBluSpawnState(other);
    }
}

// The human touches a BLU respawn room (CFuncRespawnRoom::PointIsWithin or
// a touch, as PointInRespawnRoom counts it): its box against the room's brush.
bool IsAotInBluSpawnRoom(int client)
{
    return IsAotInSpawnRoomOf(client, view_as<int>(TFTeam_Blue));
}

bool IsAotInSpawnRoomOf(int client, int team)
{
    float origin[3];
    float mins[3];
    float maxs[3];
    GetClientAbsOrigin(client, origin);
    GetClientMins(client, mins);
    GetClientMaxs(client, maxs);
    int room = -1;
    while ((room = FindEntityByClassname(room, "func_respawnroom")) != -1)
    {
        if (GetEntProp(room, Prop_Send, "m_iTeamNum") != team)
        {
            continue;
        }
        TR_ClipRayHullToEntity(origin, origin, mins, maxs, MASK_ALL, room);
        if (TR_StartSolid() || TR_DidHit())
        {
            return true;
        }
    }
    return false;
}

void TickAotBluSpawn()
{
    RespawnAotDeadBluHumans();
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotClient(client))
        {
            UpdateAotBluSpawnState(client);
        }
    }
}

void UpdateAotBluSpawnState(int client)
{
    bool inside = IsAotBluHuman(client) && IsPlayerAlive(client) && IsAotMvmGame() && IsAotInBluSpawnRoom(client);
    bool protect = inside && !IsAotReversed();
    if (protect != g_AotBluSpawnProtected[client])
    {
        g_AotBluSpawnProtected[client] = protect;
        if (protect)
        {
            TF2_AddCondition(client, TFCond_UberchargedHidden, TFCondDuration_Infinite);
            AddAotPlayerAttribute(client, "no_attack", 1.0);
        }
        else if (IsAotClient(client) && IsPlayerAlive(client))
        {
            TF2_RemoveCondition(client, TFCond_UberchargedHidden);
            RemoveAotPlayerAttribute(client, "no_attack");
        }
        AotTrace("blu_spawn_protect", "client=%d on=%d", client, protect);
    }
    SetAotSpawnUpgradeZone(client, inside);
    HoldAotBluSpawnExit(client, inside);
}

// The plugin unloads (modes.inc): nobody else ends what has no end of its own.
void EndAotBluSpawnStates()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (g_AotBluSpawnProtected[client] && IsAotClient(client) && IsPlayerAlive(client))
        {
            TF2_RemoveCondition(client, TFCond_UberchargedHidden);
            RemoveAotPlayerAttribute(client, "no_attack");
        }
        g_AotBluSpawnProtected[client] = false;
        ResetAotSpawnUpgradeZone(client);
    }
}

// A spawn clears conditions and attributes: the state starts over and is
// checked again once the human stands in the room.
void OnAotBluSpawnPlayerSpawn(int client)
{
    g_AotBluSpawnProtected[client] = false;
    g_AotBluDiedAt[client] = 0.0;
    ResetAotSpawnUpgradeZone(client);
    RequestFrame(Frame_AotCheckBluSpawn, GetClientUserId(client));
}

public void Frame_AotCheckBluSpawn(any userid)
{
    int client = GetClientOfUserId(userid);
    if (IsAotClient(client))
    {
        UpdateAotBluSpawnState(client);
    }
}

void ForgetAotBluSpawnClient(int client)
{
    g_AotBluSpawnProtected[client] = false;
    g_AotBluDiedAt[client] = 0.0;
    ResetAotSpawnUpgradeZone(client);
}

// Spawn protection, for the other modules: the human is in BLU's spawn room
// and may not attack or be hurt.
bool IsAotBluHumanProtected(int client)
{
    return IsAotClient(client) && g_AotBluSpawnProtected[client];
}
