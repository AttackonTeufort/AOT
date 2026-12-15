// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_OBJECTIVE_INCLUDED
    #endinput
#endif
#define _AOT_OBJECTIVE_INCLUDED

// AOT: what the robots walk to. On a CTF map that is RED's intel, which they
// carry home like a bomb. A control point, King of the Hill or Payload map has
// no flag at all, and TF2's robots stand still in their spawn room when there
// is nothing to carry (the self-test found every robot waiting there, where it
// cannot be hurt). There AOT puts an invisible marker on the map's objective
// for the robots to walk to (robot_goal.inc): the payload cart, the hill, or
// the next control point BLU may capture, followed every second. A map with
// none of these gets the marker on a living RED player instead, moved to
// another one every aot_marker_interval seconds. A plugin that leads the
// robots its own way turns it off with AOT_OnRobotMarker.
// Reversed (robot_team.inc) the colors swap and nothing else: the robots on
// RED go for BLU's intel and carry it to RED's capture zone, and the marker
// goes on BLU's objective or a living BLU player. "RED's intel" below means
// the defenders' intel. With the humans attacking as BLU (blu_attack.inc) the
// map keeps its colors: the humans carry RED's intel to BLU's zone, and the
// robots on RED walk to the marker on BLU's objective or on a BLU player.
// Included from aot.sp.

#define AOT_MARKER_NAME "aot_robot_marker"
#define AOT_MARKER_SOUND "mvm/mvm_used_powerup.wav"
// item_teamflag m_nFlagStatus: dropped.
#define AOT_FLAG_DROPPED 2

// An entity reference: TF2 removes the marker on a round reset and hands its
// index to the next entity.
int g_AotMarker = INVALID_ENT_REFERENCE;
float g_NextAotMarkerCheckAt;
float g_NextAotMarkerMoveAt;
// The objective the marker is on ("cart", "hill", "point"; "" on a player),
// its point index, and where the marker was put for it.
char g_AotMarkerGoal[8];
int g_AotMarkerGoalIndex = -1;
float g_AotMarkerGoalAt[3];
// The marker follows a moving cart once it is this far from it.
#define AOT_MARKER_FOLLOW 32.0

// ---- The map's own flags ------------------------------------------------------

// The defenders' intel on a CTF map (CTF flag type; RED's, or BLU's when
// reversed).
bool IsAotRedIntel(int flag)
{
    return GetEntProp(flag, Prop_Send, "m_nType") == 0 && GetAotFlagTeam(flag) == GetAotDefendTeam();
}

// The attacking side's own intel on a CTF map.
bool IsAotAttackersOwnIntel(int flag)
{
    return GetEntProp(flag, Prop_Send, "m_nType") == 0 && GetAotFlagTeam(flag) == GetAotAttackSide();
}

// A map entity gets its team only after it has spawned (CBaseEntity::Activate);
// until then, the team the map gives it. An intel a round restart just made is
// hidden as it spawns (marker_hide.inc), so its side has to be known by then.
int GetAotFlagTeam(int flag)
{
    int team = GetEntProp(flag, Prop_Send, "m_iTeamNum");
    return team != 0 ? team : GetEntProp(flag, Prop_Data, "m_iInitialTeamNum");
}

// A flag the robots go for by themselves: RED's intel, or a bomb that is not
// RED's. Switched-off flags and AOT's own marker do not count.
bool IsAotRobotGoalFlag(int flag)
{
    if (flag == GetAotMarker() || (GetEntProp(flag, Prop_Send, "m_bDisabled") && !IsAotIntelLeaving(flag)))
    {
        return false;
    }
    int type = GetEntProp(flag, Prop_Send, "m_nType");
    return IsAotRedIntel(flag) || (type >= 1 && type <= 3 && GetEntProp(flag, Prop_Send, "m_iTeamNum") != GetAotDefendTeam());
}

// Mann vs. Machine hands a flag that is home to a robot that spawned less
// than a second ago, without a touch (CTFBotFetchFlag), as an mvm_ map's
// bomb waits in the robots' spawn. RED's intel would jump into BLU's spawn
// room and the robots would never enter RED's base. So while it is home it
// counts as dropped where it lies, and the robots walk to it. Held every
// frame: a robot can spawn in the frame the intel goes home again.
#define AOT_MAX_RED_INTEL 4
int g_AotRedIntel[AOT_MAX_RED_INTEL];
int g_AotRedIntelCount;

// RED's intel flags of the map, found again every tick: a round restart
// makes new ones.
void FindAotRedIntel()
{
    g_AotRedIntelCount = 0;
    if (!g_AotRuntime)
    {
        return;
    }
    int marker = GetAotMarker();
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1 && g_AotRedIntelCount < AOT_MAX_RED_INTEL)
    {
        if (flag == marker)
        {
            continue;
        }
        if (IsAotRedIntel(flag))
        {
            // The attackers' own until a side switch: on again.
            if (ForgetAotZoneOff(flag))
            {
                AcceptEntityInput(flag, "Enable");
            }
            g_AotRedIntel[g_AotRedIntelCount++] = EntIndexToEntRef(flag);
            HideAotRedIntelFromRed(flag);
        }
        // Reversed, a robot is on BLU for one frame before it moves to RED
        // (robot_team.inc), and then the robots' own intel is the enemy's
        // and would be handed to it. Held as dropped instead, it drew every
        // robot to it to send it home, which a robot cannot do in Mann vs.
        // Machine: the in-game check saw them stand on it all wave on 2Fort.
        // Nobody takes this intel on any side, and its icon was on every
        // player's HUD all game. So it is switched off.
        else if (IsAotAttackersOwnIntel(flag))
        {
            KeepAotRobotIntelOff(flag);
        }
    }
    HoldAotRedIntelDropped();
    if (g_AotRedIntelCount > 0)
    {
        DisableAotRedCaptureZones();
    }
}

// The attacking side's own intel: off, and so left out of every HUD.
void KeepAotRobotIntelOff(int flag)
{
    if (!GetEntProp(flag, Prop_Send, "m_bDisabled"))
    {
        SetEntProp(flag, Prop_Send, "m_bVisibleWhenDisabled", 0);
        AcceptEntityInput(flag, "Disable");
        RememberAotZoneOff(flag);
        AotTrace("robot_intel_off", "flag=%d", flag);
    }
}

// RED's capture zone on a CTF map is where RED's intel sits, and a robot
// that picks the intel up there deploys it on the spot: the in-game check
// saw it on 2Fort, Turbine and Foundry. RED never captures on AOT, so its
// zones are off and the robots carry the intel to BLU's. Reversed, BLU's
// zones are off and RED's, the robots' now, are on again if AOT turned them
// off (a side switch between waves).
#define AOT_MAX_ZONES_OFF 8
int g_AotZonesOff[AOT_MAX_ZONES_OFF] = {INVALID_ENT_REFERENCE, ...};

void DisableAotRedCaptureZones()
{
    int defend = GetAotDefendTeam();
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        int team = GetEntProp(zone, Prop_Send, "m_iTeamNum");
        bool off = GetEntProp(zone, Prop_Send, "m_bDisabled") != 0;
        if (team == defend && !off)
        {
            AcceptEntityInput(zone, "Disable");
            RememberAotZoneOff(zone);
            AotTrace("red_zone_off", "zone=%d team=%d", zone, team);
        }
        else if (team != defend && off && ForgetAotZoneOff(zone))
        {
            AcceptEntityInput(zone, "Enable");
            AotTrace("zone_on", "zone=%d team=%d", zone, team);
        }
    }
}

void RememberAotZoneOff(int zone)
{
    int ref = EntIndexToEntRef(zone);
    for (int index = 0; index < AOT_MAX_ZONES_OFF; index++)
    {
        int held = EntRefToEntIndex(g_AotZonesOff[index]);
        if (held == INVALID_ENT_REFERENCE || g_AotZonesOff[index] == ref)
        {
            g_AotZonesOff[index] = ref;
            return;
        }
    }
}

// True when AOT had turned this zone off.
bool ForgetAotZoneOff(int zone)
{
    int ref = EntIndexToEntRef(zone);
    for (int index = 0; index < AOT_MAX_ZONES_OFF; index++)
    {
        if (g_AotZonesOff[index] == ref)
        {
            g_AotZonesOff[index] = INVALID_ENT_REFERENCE;
            return true;
        }
    }
    return false;
}

void HoldAotRedIntelDropped()
{
    for (int index = 0; index < g_AotRedIntelCount; index++)
    {
        int flag = EntRefToEntIndex(g_AotRedIntel[index]);
        if (flag == INVALID_ENT_REFERENCE || GetEntProp(flag, Prop_Send, "m_bDisabled") || GetEntProp(flag, Prop_Send, "m_nFlagStatus") != 0)
        {
            continue;
        }
        SetEntProp(flag, Prop_Send, "m_nFlagStatus", AOT_FLAG_DROPPED);
        // A dropped flag goes home when this runs out; it is home already.
        SetEntPropFloat(flag, Prop_Send, "m_flResetTime", GetGameTime() + 3600.0);
    }
}

public void OnGameFrame()
{
    if (g_AotRedIntelCount > 0 && g_AotRuntime)
    {
        HoldAotRedIntelDropped();
        SyncAotHiddenIntel();
    }
}

bool HasAotRobotGoalFlag()
{
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        if (IsAotRobotGoalFlag(flag))
        {
            return true;
        }
    }
    return false;
}

// ---- The marker ----------------------------------------------------------------

int GetAotMarker()
{
    int entity = EntRefToEntIndex(g_AotMarker);
    if (entity == INVALID_ENT_REFERENCE || !IsValidEntity(entity))
    {
        g_AotMarker = INVALID_ENT_REFERENCE;
        return -1;
    }
    return entity;
}

// Only during a wave on an AOT map with no flag, and not when a plugin leads
// the robots itself. With the humans attacking (blu_attack.inc) RED's intel is
// theirs to take, so the defending robots get the marker on every map.
bool IsAotMarkerWanted()
{
    if (!g_AotRuntime || GameRules_GetRoundState() != RoundState_RoundRunning || (!IsAotBluAttack() && HasAotRobotGoalFlag()))
    {
        return false;
    }
    Action result = Plugin_Continue;
    Call_StartForward(g_AotMarkerForward);
    Call_Finish(result);
    return result < Plugin_Handled;
}

// The marker is a neutral flag of the bomb's type, so robots come for it. Two
// things keep it from becoming a bomb: nobody can touch it, and it is kept
// "dropped" (TF2 hands a flag that is "home" straight to a robot that just
// spawned, without a touch).
void HoldAotMarkerDropped()
{
    int flag = GetAotMarker();
    if (flag == -1)
    {
        return;
    }
    int owner = GetEntPropEnt(flag, Prop_Send, "m_hOwnerEntity");
    if (owner >= 1 && owner <= MaxClients)
    {
        // A robot got it in the moment it was home: take it back and put it
        // on a player again.
        AcceptEntityInput(flag, "ForceDrop");
        g_NextAotMarkerMoveAt = 0.0;
    }
    SetEntProp(flag, Prop_Send, "m_nFlagStatus", AOT_FLAG_DROPPED);
    // A dropped flag goes home when this runs out.
    SetEntPropFloat(flag, Prop_Send, "m_flResetTime", GetGameTime() + 600.0);
    KeepAotEntityUnsent(flag);
}

int CreateAotMarker()
{
    int entity = GetAotMarker();
    if (entity != -1)
    {
        return entity;
    }
    entity = CreateEntityByName("item_teamflag");
    if (entity == -1)
    {
        return -1;
    }
    DispatchKeyValue(entity, "targetname", AOT_MARKER_NAME);
    DispatchKeyValue(entity, "StartDisabled", "0");
    // Type 1 is the bomb's own type.
    DispatchKeyValue(entity, "GameType", "1");
    DispatchKeyValue(entity, "TeamNum", "0");
    // 600 s or more: in Mann vs. Machine a dropped flag then puts no return
    // clock over itself (CCaptureFlag::Drop).
    DispatchKeyValue(entity, "ReturnTime", "600");
    if (!DispatchSpawn(entity))
    {
        AcceptEntityInput(entity, "Kill");
        LogError("AOT could not create the robot marker on %s", g_AotMap);
        return -1;
    }
    SetEntityRenderMode(entity, RENDER_NONE);
    HideAotMarkerFromPlayers(entity);
    SDKHook(entity, SDKHook_StartTouch, OnAotMarkerTouch);
    SDKHook(entity, SDKHook_Touch, OnAotMarkerTouch);
    g_AotMarker = EntIndexToEntRef(entity);
    return entity;
}

public Action OnAotMarkerTouch(int entity, int other)
{
    // Nobody takes it: not a robot, which would carry it home, and not a player.
    return Plugin_Handled;
}

void RemoveAotMarker()
{
    int flag = GetAotMarker();
    if (flag != -1)
    {
        // Back to an ordinary flag at home first, then gone at once, not at
        // the end of the frame: a round restart may follow in this frame.
        SetEntProp(flag, Prop_Send, "m_nFlagStatus", 0);
        SetEntPropFloat(flag, Prop_Send, "m_flResetTime", 0.0);
        RemoveEntity(flag);
    }
    g_AotMarker = INVALID_ENT_REFERENCE;
    g_AotMarkerGoal[0] = '\0';
    g_AotMarkerGoalIndex = -1;
}

// A living human-side player (RED; BLU when reversed or attacking) for the
// robots to walk to:
// one out on the map before
// one in a spawn room, which the robots cannot enter (a marker there left
// them standing in their own spawn room on rd_asteroid and cp_steel), and a
// human before a bot.
int FindAotMarkerTarget()
{
    // 0: human outside, 1: bot outside, 2: human in a spawn room, 3: bot in one.
    int found[4][MAXPLAYERS + 1];
    int counts[4];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || GetClientTeam(client) != GetAotTargetTeam() || !IsPlayerAlive(client))
        {
            continue;
        }
        float origin[3];
        GetClientAbsOrigin(client, origin);
        int rank = (IsAotInRespawnRoom(origin) ? 2 : 0) + (IsFakeClient(client) ? 1 : 0);
        found[rank][counts[rank]++] = client;
    }
    for (int rank = 0; rank < 4; rank++)
    {
        if (counts[rank] > 0)
        {
            return found[rank][GetRandomInt(0, counts[rank] - 1)];
        }
    }
    return -1;
}

void MoveAotMarker()
{
    int target = FindAotMarkerTarget();
    if (target == -1)
    {
        return;
    }
    float origin[3];
    GetClientAbsOrigin(target, origin);
    MoveAotPointOutOfSpawn(origin);
    origin[2] += 36.0;
    if (!PlaceAotMarker(origin))
    {
        return;
    }
    g_AotMarkerGoal[0] = '\0';
    g_AotMarkerGoalIndex = -1;
    EmitSoundToAll(AOT_MARKER_SOUND, GetAotMarker());
    PrintHintText(target, "The robots are coming for you");
    AotTrace("robot_marker", "client=%d", target);
}

// The marker at origin, made when there is none. False when it cannot be made.
bool PlaceAotMarker(const float origin[3])
{
    int flag = CreateAotMarker();
    if (flag == -1)
    {
        return false;
    }
    AcceptEntityInput(flag, "ForceDrop");
    TeleportEntity(flag, origin, NULL_VECTOR, NULL_VECTOR);
    SetEntityRenderMode(flag, RENDER_NONE);
    HoldAotMarkerDropped();
    return true;
}

// The marker on the map's objective. False when the map has none now.
bool MoveAotMarkerToGoal()
{
    float origin[3];
    char kind[8];
    int index;
    if (!FindAotRobotGoal(origin, kind, sizeof(kind), index))
    {
        return false;
    }
    bool changed = !StrEqual(kind, g_AotMarkerGoal) || index != g_AotMarkerGoalIndex;
    if (!changed && GetAotMarker() != -1 && GetVectorDistance(origin, g_AotMarkerGoalAt) < AOT_MARKER_FOLLOW)
    {
        return true;
    }
    float place[3];
    place = origin;
    // A point stays where it is, so it is worth the look.
    if (index != -1)
    {
        MoveAotPointOntoMesh(place);
    }
    if (!PlaceAotMarker(place))
    {
        return false;
    }
    g_AotMarkerGoalAt = origin;
    if (changed)
    {
        strcopy(g_AotMarkerGoal, sizeof(g_AotMarkerGoal), kind);
        g_AotMarkerGoalIndex = index;
        LogMessage("AOT: the robots on %s go for the %s (point index %d) at %.0f %.0f %.0f", g_AotMap, kind, index, origin[0], origin[1], origin[2]);
        AotTrace("robot_goal", "kind=%s index=%d x=%.0f y=%.0f z=%.0f", kind, index, origin[0], origin[1], origin[2]);
    }
    return true;
}

void TickAotMarker()
{
    if (!AotDue(g_NextAotMarkerCheckAt, 1.0))
    {
        return;
    }
    if (!IsAotMarkerWanted())
    {
        RemoveAotMarker();
        return;
    }
    HoldAotMarkerDropped();
    if (MoveAotMarkerToGoal())
    {
        return;
    }
    // No objective: a player. At once when the marker was on an objective.
    float interval = g_CvarAotMarkerInterval.FloatValue;
    if (g_AotMarkerGoal[0] != '\0')
    {
        g_NextAotMarkerMoveAt = 0.0;
    }
    if (AotDue(g_NextAotMarkerMoveAt, interval < 5.0 ? 5.0 : interval))
    {
        MoveAotMarker();
    }
}
