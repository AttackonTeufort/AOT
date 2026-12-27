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
// Where the marker belongs, when robot_reach.inc next looks whether the robots
// can walk there, and whether it moved the marker because they cannot.
float g_AotMarkerPlaceAt[3];
float g_NextAotReachAt;
bool g_AotReachMoved;

// ---- The map's own flags ------------------------------------------------------

// The defenders' intel on a CTF map (CTF flag type; RED's, or BLU's when
// reversed).
bool IsAotRedIntel(int flag)
{
    return GetEntProp(flag, Prop_Send, "m_nType") == 0 && GetAotFlagTeam(flag) == GetAotDefendTeam();
}

// An intel nobody has a use for on AOT: the attacking side's own on a CTF map,
// or one of no team (htf_marshlands: both teams fight over it and hold it).
bool IsAotAttackersOwnIntel(int flag)
{
    if (GetEntProp(flag, Prop_Send, "m_nType") != 0)
    {
        return false;
    }
    int team = GetAotFlagTeam(flag);
    return team == 0 || team == GetAotAttackSide();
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
    if (IsAotMarkerFlag(flag) || (GetEntProp(flag, Prop_Send, "m_bDisabled") && !IsAotIntelLeaving(flag)))
    {
        return false;
    }
    int type = GetEntProp(flag, Prop_Send, "m_nType");
    return IsAotRedIntel(flag) || (type >= 1 && type <= 3 && GetEntProp(flag, Prop_Send, "m_iTeamNum") != GetAotDefendTeam());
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
    int ref = AotEntRef(zone);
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
    int ref = AotEntRef(zone);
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
    if (flag != -1 && HoldAotFlagDropped(flag))
    {
        // A robot got it in the moment it was home: put it on a player again.
        g_NextAotMarkerMoveAt = 0.0;
    }
}

// Any of AOT's markers (robot_spread.inc has more). True when a robot had it.
bool HoldAotFlagDropped(int flag)
{
    int owner = GetEntPropEnt(flag, Prop_Send, "m_hOwnerEntity");
    bool taken = owner >= 1 && owner <= MaxClients;
    if (taken)
    {
        // A robot got it in the moment it was home: take it back.
        AcceptEntityInput(flag, "ForceDrop");
    }
    SetEntProp(flag, Prop_Send, "m_nFlagStatus", AOT_FLAG_DROPPED);
    // A dropped flag goes home when this runs out.
    SetEntPropFloat(flag, Prop_Send, "m_flResetTime", GetGameTime() + 600.0);
    KeepAotEntityUnsent(flag);
    return taken;
}

int CreateAotMarker()
{
    int entity = GetAotMarker();
    if (entity != -1)
    {
        return entity;
    }
    entity = MakeAotMarkerFlag();
    if (entity != -1)
    {
        g_AotMarker = AotEntRef(entity);
    }
    return entity;
}

// A new marker, hidden and untouchable, or -1.
int MakeAotMarkerFlag()
{
    int entity = CreateEntityByName("item_teamflag");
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
    return entity;
}

public Action OnAotMarkerTouch(int entity, int other)
{
    // Nobody takes it: not a robot, which would carry it home, and not a player.
    return Plugin_Handled;
}

void RemoveAotMarker()
{
    StopAotSpread();
    int flag = GetAotMarker();
    if (flag != -1)
    {
        DeleteAotMarkerFlag(flag);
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
    RestartAotMarkerReach();
    g_AotMarkerGoal[0] = '\0';
    g_AotMarkerGoalIndex = -1;
    EmitSoundToAll(AOT_MARKER_SOUND, GetAotMarker());
    char hint[AOT_HINT_TEXT];
    AotText(target, hint, sizeof(hint), "The robots are coming for you!");
    PrintHintText(target, "%s", hint);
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
    g_AotMarkerPlaceAt = origin;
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
    bool fresh = changed || GetAotMarker() == -1;
    // A cart that rolls on out of the robots' reach, and a zone that rides on
    // a train (pd_selbyen), on the mesh at one moment and off it at the next:
    // the marker stays where they can walk to until the next look.
    if (!fresh && (g_AotReachMoved || StrEqual(kind, "zone")))
    {
        g_AotReachMoved = true;
        g_AotMarkerPlaceAt = place;
    }
    else if (!PlaceAotMarker(place))
    {
        return false;
    }
    if (fresh)
    {
        RestartAotMarkerReach();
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
    TickAotMarkerReach();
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
    MoveAotMarkerToItsPlace();
}

// Back to an ordinary flag at home first, then gone at once, not at the end
// of the frame: a round restart may follow in this frame.
void DeleteAotMarkerFlag(int flag)
{
    SetEntProp(flag, Prop_Send, "m_nFlagStatus", 0);
    SetEntPropFloat(flag, Prop_Send, "m_flResetTime", 0.0);
    RemoveEntity(flag);
}

void MoveAotMarkerToItsPlace()
{
    if (MoveAotMarkerToGoal())
    {
        // On a point: the other open points get markers too (robot_spread.inc).
        if (g_AotMarkerGoalIndex != -1)
        {
            PlaceAotSpreadMarkers();
        }
        else
        {
            StopAotSpread();
        }
        return;
    }
    StopAotSpread();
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
