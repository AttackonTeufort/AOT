// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_PD_WAY_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_PD_WAY_INCLUDED

// Player Destruction (#71), the zones robots cannot walk to. TF2's robot with
// a pickup walks to the middle of its team's zone, and stands still when its
// mesh has no way there. That was so on seven of the twelve pd_ maps:
//   - on five (pd_circus, pd_cursed_cove_event, pd_farmageddon,
//     pd_mannsylvania, pd_pit_of_death_event) the zone is in an underworld that
//     players enter through a teleporter the map opens now and then. No mesh
//     is made in there. The robots bank at the teleporter instead: AOT puts the
//     zone there, on while the teleporter is open and off while it is shut, and
//     the teleporter does not take the robots along;
//   - on two (pd_atom_smash, pd_monster_bash) it is an island in a pit, over
//     bridges that the mesh does not have. The marker goes to the nearest
//     ground the robots can walk to (robot_reach.inc), and the zone with it.
// A zone they can walk to stays where the map has it, and so does one that
// rides on something. Only with the robots attacking: humans know the way.
// A zone that is moved gets a model that is no brush: TF2 looks for the players
// in a brush model's own shape, whatever size and solid type the entity has,
// and that shape can be thousands of units from the entity's origin.
// pd_mannsylvania opens its underworld in turns that start when its 30 s round
// timer is over. AOT switches the map's timers off (map_rules.inc), so it
// starts the turns itself as a wave begins.
// The map's win is held back as well: with a finale of no length
// (pd_snowville_event) TF2 ends the round on the last point before AOT sees
// it, so AOT loses the wave on that point itself.
// Included from aot.sp, after goal_pd_zone.inc.

#define AOT_PD_MAX_WAYS 12
// A teleporter leads to a zone when it comes out this near to it and starts
// this far from it, nearer to a spawn than the zone is. Measured on all twelve
// maps: it picks each underworld's entrances and nothing else.
#define AOT_PD_WAY_LEADS 3500.0
#define AOT_PD_WAY_STARTS 4500.0
// A teleporter that moved this far (a ship's) has a new place.
#define AOT_PD_WAY_FOLLOW 96.0
// A zone without a teleporter is not moved further than this.
#define AOT_PD_ZONE_REACH 800.0
// The model of a moved zone, which TF2 does not draw.
#define AOT_PD_ZONE_MODEL "models/error.mdl"

// The zone these are about, as an entity reference, and how the map had it.
int g_AotPdWayZone = INVALID_ENT_REFERENCE;
float g_AotPdZoneHome[3];
float g_AotPdZoneMins[3];
float g_AotPdZoneMaxs[3];
char g_AotPdZoneModel[PLATFORM_MAX_PATH];
// It is away from its place, and where; AOT turned it off.
bool g_AotPdZonePut;
float g_AotPdZoneAt[3];
bool g_AotPdZoneShut;
// Its teleporters for the robots' team, the one they use, and that one's place.
int g_AotPdWays[AOT_PD_MAX_WAYS] = {INVALID_ENT_REFERENCE, ...};
int g_AotPdWayCount;
int g_AotPdWay = INVALID_ENT_REFERENCE;
float g_AotPdWayMiddle[3];
float g_AotPdWayAt[3];
bool g_AotPdBankHooked;
// The map's timer that AOT ended, as an entity reference.
int g_AotPdEndedTimer = INVALID_ENT_REFERENCE;

// ---- The teleporters ---------------------------------------------------------------

// The entity with this name, or -1.
int FindAotPdNamed(const char[] name)
{
    char other[64];
    int last = GetMaxEntities();
    for (int entity = MaxClients + 1; entity < last; entity++)
    {
        if (!IsValidEntity(entity) || !HasEntProp(entity, Prop_Data, "m_iName"))
        {
            continue;
        }
        GetEntPropString(entity, Prop_Data, "m_iName", other, sizeof(other));
        if (StrEqual(other, name, false))
        {
            return entity;
        }
    }
    return -1;
}

float GetAotPdSpawnGap(const float place[3])
{
    float nearest = -1.0;
    float origin[3];
    int spawn = -1;
    while ((spawn = FindEntityByClassname(spawn, "info_player_teamspawn")) != -1)
    {
        GetEntPropVector(spawn, Prop_Data, "m_vecAbsOrigin", origin);
        float gap = GetVectorDistance(origin, place);
        if (nearest < 0.0 || gap < nearest)
        {
            nearest = gap;
        }
    }
    return nearest;
}

// The team a trigger's filter lets in; 0 for both.
int GetAotPdTriggerTeam(int trigger)
{
    int filter = GetEntPropEnt(trigger, Prop_Data, "m_hFilter");
    if (filter == -1)
    {
        return 0;
    }
    char classname[32];
    GetEntityClassname(filter, classname, sizeof(classname));
    return StrEqual(classname, "filter_activator_tfteam") ? GetEntProp(filter, Prop_Data, "m_iTeamNum") : 0;
}

bool IsAotPdWayTo(int trigger, const float zone[3])
{
    char target[64];
    GetEntPropString(trigger, Prop_Data, "m_target", target, sizeof(target));
    float middle[3];
    GetAotEntityCenter(trigger, middle);
    if (target[0] == '\0' || GetVectorDistance(middle, zone) < AOT_PD_WAY_STARTS || GetAotPdSpawnGap(middle) >= GetAotPdSpawnGap(zone))
    {
        return false;
    }
    int end = FindAotPdNamed(target);
    if (end == -1)
    {
        return false;
    }
    float landing[3];
    GetEntPropVector(end, Prop_Data, "m_vecAbsOrigin", landing);
    return GetVectorDistance(landing, zone) < AOT_PD_WAY_LEADS;
}

// The robots' teleporters to the zone. None of them takes a robot along.
void FindAotPdWays(const float zone[3], int team)
{
    g_AotPdWayCount = 0;
    g_AotPdWay = INVALID_ENT_REFERENCE;
    int trigger = -1;
    while (g_AotPdWayCount < AOT_PD_MAX_WAYS && (trigger = FindEntityByClassname(trigger, "trigger_teleport")) != -1)
    {
        int filter = GetAotPdTriggerTeam(trigger);
        if ((filter != 0 && filter != team) || !IsAotPdWayTo(trigger, zone))
        {
            continue;
        }
        g_AotPdWays[g_AotPdWayCount++] = AotEntRef(trigger);
        SDKUnhook(trigger, SDKHook_Touch, OnAotPdWayTouch);
        SDKHook(trigger, SDKHook_Touch, OnAotPdWayTouch);
    }
}

public Action OnAotPdWayTouch(int trigger, int other)
{
    return IsAotClient(other) && IsAotRobot(other) && !IsAotBluAttack() ? Plugin_Handled : Plugin_Continue;
}

bool IsAotPdWayOpen(int ref)
{
    int trigger = EntRefToEntIndex(ref);
    return trigger != INVALID_ENT_REFERENCE && !GetEntProp(trigger, Prop_Data, "m_bDisabled");
}

// The robots keep to an open teleporter until it shuts, then take the open one
// nearest to a carrier. False when all are shut: they wait at the last one.
bool PickAotPdWay(int team)
{
    float middle[3];
    int way = g_AotPdWay;
    if (!IsAotPdWayOpen(way))
    {
        int first = INVALID_ENT_REFERENCE;
        int best = INVALID_ENT_REFERENCE;
        float bestGap = -1.0;
        for (int index = 0; index < g_AotPdWayCount; index++)
        {
            int trigger = EntRefToEntIndex(g_AotPdWays[index]);
            if (trigger == INVALID_ENT_REFERENCE)
            {
                continue;
            }
            if (first == INVALID_ENT_REFERENCE)
            {
                first = g_AotPdWays[index];
            }
            if (!IsAotPdWayOpen(g_AotPdWays[index]))
            {
                continue;
            }
            GetAotEntityCenter(trigger, middle);
            float gap = GetAotPdCarrierGap(team, middle);
            gap = gap >= 0.0 ? gap : GetAotPdRobotGap(middle, true);
            if (best == INVALID_ENT_REFERENCE || (gap >= 0.0 && gap < bestGap))
            {
                best = g_AotPdWays[index];
                bestGap = gap;
            }
        }
        if (best != INVALID_ENT_REFERENCE)
        {
            way = best;
        }
        else if (EntRefToEntIndex(way) == INVALID_ENT_REFERENCE)
        {
            way = first;
        }
    }
    if (EntRefToEntIndex(way) == INVALID_ENT_REFERENCE)
    {
        return false;
    }
    bool open = IsAotPdWayOpen(way);
    GetAotEntityCenter(EntRefToEntIndex(way), middle);
    // A shut one that moves off (a ship that sails) keeps its place.
    if (way != g_AotPdWay || (open && GetVectorDistance(middle, g_AotPdWayMiddle) > AOT_PD_WAY_FOLLOW))
    {
        if (way != g_AotPdWay)
        {
            AotTrace("aot_pd_way", "way=%d of=%d open=%d x=%.0f y=%.0f z=%.0f", EntRefToEntIndex(way), g_AotPdWayCount, open, middle[0], middle[1], middle[2]);
        }
        g_AotPdWay = way;
        g_AotPdWayMiddle = middle;
        g_AotPdWayAt = middle;
        DropAotGoalToGround(g_AotPdWayAt);
    }
    return open;
}

// ---- The zone's place --------------------------------------------------------------

// Where the robots are sent for this zone: its teleporter, or the zone's own
// place, also while the zone is away from it.
void GetAotPdZonePlace(int zone, float place[3])
{
    if (AotEntRef(zone) != g_AotPdWayZone || (!g_AotPdZonePut && g_AotPdWayCount == 0))
    {
        GetAotEntityCenter(zone, place);
    }
    else if (g_AotPdWayCount > 0)
    {
        // On the ground already.
        place = g_AotPdWayAt;
        return;
    }
    else
    {
        for (int axis = 0; axis < 3; axis++)
        {
            place[axis] = g_AotPdZoneHome[axis] + (g_AotPdZoneMins[axis] + g_AotPdZoneMaxs[axis]) * 0.5;
        }
    }
    DropAotGoalToGround(place);
}

// A box a carrier stands in, at a spot 8 units over the ground.
void PutAotPdZone(int zone, const float spot[3])
{
    if (g_AotPdZonePut && GetVectorDistance(spot, g_AotPdZoneAt) < 32.0)
    {
        return;
    }
    if (!g_AotPdZonePut)
    {
        // Off the brush's solid type before the model that has no brush.
        RunAotScript(zone, "self.SetSolid(2)");
        PrecacheModel(AOT_PD_ZONE_MODEL);
        SetEntityModel(zone, AOT_PD_ZONE_MODEL);
        RunAotScript(zone, "self.SetSize(Vector(-160,-160,-32),Vector(160,160,144))");
    }
    g_AotPdZonePut = true;
    g_AotPdZoneAt = spot;
    TeleportEntity(zone, spot, NULL_VECTOR, NULL_VECTOR);
    AotTrace("aot_pd_zone_put", "zone=%d x=%.0f y=%.0f z=%.0f", zone, spot[0], spot[1], spot[2]);
}

// The zone as the map had it.
void ReturnAotPdZone()
{
    int zone = EntRefToEntIndex(g_AotPdWayZone);
    if (zone != INVALID_ENT_REFERENCE)
    {
        if (g_AotPdZonePut)
        {
            SetEntityModel(zone, g_AotPdZoneModel);
            RunAotScript(zone, "self.SetSolid(1);self.SetSize(Vector(%f,%f,%f),Vector(%f,%f,%f))", g_AotPdZoneMins[0], g_AotPdZoneMins[1], g_AotPdZoneMins[2],
                g_AotPdZoneMaxs[0], g_AotPdZoneMaxs[1], g_AotPdZoneMaxs[2]);
            TeleportEntity(zone, g_AotPdZoneHome, NULL_VECTOR, NULL_VECTOR);
            AotTrace("aot_pd_zone_put", "zone=%d home=1", zone);
        }
        if (g_AotPdZoneShut)
        {
            AcceptEntityInput(zone, "Enable");
        }
    }
    g_AotPdZonePut = false;
    g_AotPdZoneShut = false;
}

void ShutAotPdZone(int zone, bool shut)
{
    if (shut && !GetEntProp(zone, Prop_Data, "m_bDisabled"))
    {
        g_AotPdZoneShut = true;
        AcceptEntityInput(zone, "Disable");
    }
    else if (!shut && g_AotPdZoneShut)
    {
        g_AotPdZoneShut = false;
        AcceptEntityInput(zone, "Enable");
    }
}

// Every tick with the robots attacking: their zone is where they can walk to.
void KeepAotPdZoneInReach(int zone, int team)
{
    int ref = AotEntRef(zone);
    if (ref != g_AotPdWayZone)
    {
        ReturnAotPdZone();
        g_AotPdWayZone = ref;
        GetEntPropVector(zone, Prop_Data, "m_vecAbsOrigin", g_AotPdZoneHome);
        GetEntPropVector(zone, Prop_Data, "m_vecMins", g_AotPdZoneMins);
        GetEntPropVector(zone, Prop_Data, "m_vecMaxs", g_AotPdZoneMaxs);
        GetEntPropString(zone, Prop_Data, "m_ModelName", g_AotPdZoneModel, sizeof(g_AotPdZoneModel));
        float middle[3];
        GetAotEntityCenter(zone, middle);
        FindAotPdWays(middle, team);
    }
    if (GetEntPropEnt(zone, Prop_Data, "m_hMoveParent") != -1)
    {
        return;
    }
    bool ways = g_AotPdWayCount > 0;
    if (ways)
    {
        int before = g_AotPdWay;
        ShutAotPdZone(zone, !PickAotPdWay(team));
        if (g_AotPdWay != before)
        {
            PutAotPdZone(zone, g_AotPdWayAt);
        }
    }
    // The marker's walk over the mesh says where the robots get to.
    int flag = GetAotMarker();
    float place[3];
    GetAotPdZonePlace(zone, place);
    if (flag == -1 || !StrEqual(g_AotMarkerGoal, "zone") || GetVectorDistance(place, g_AotMarkerPlaceAt) > 128.0)
    {
        return;
    }
    int state = GetEntProp(flag, Prop_Data, "m_iHealth");
    float spot[3];
    GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", spot);
    if (state == AOT_REACH_FOUND && !ways)
    {
        if (g_AotPdZonePut)
        {
            ReturnAotPdZone();
        }
    }
    else if (state == AOT_REACH_FOUND || (state == AOT_REACH_MISSED && (ways || GetVectorDistance(spot, place) < AOT_PD_ZONE_REACH)))
    {
        PutAotPdZone(zone, spot);
    }
}

void ResetAotPdWays()
{
    ReturnAotPdZone();
    for (int index = 0; index < g_AotPdWayCount; index++)
    {
        int trigger = EntRefToEntIndex(g_AotPdWays[index]);
        if (trigger != INVALID_ENT_REFERENCE)
        {
            SDKUnhook(trigger, SDKHook_Touch, OnAotPdWayTouch);
        }
        g_AotPdWays[index] = INVALID_ENT_REFERENCE;
    }
    g_AotPdWayCount = 0;
    g_AotPdWay = INVALID_ENT_REFERENCE;
    g_AotPdWayZone = INVALID_ENT_REFERENCE;
}

// ---- The map's turns ---------------------------------------------------------------

// A wave starts with the robots attacking: what the map does when its round
// timer is over. Only a timer without a setup (setup_gates.inc has the others),
// and once in a round: the map's turns go on by themselves.
void EndAotPdMapTimer()
{
    if (IsAotBluAttack())
    {
        return;
    }
    int timer = -1;
    while ((timer = FindEntityByClassname(timer, "team_round_timer")) != -1)
    {
        if (GetEntProp(timer, Prop_Data, "m_iHammerID") == 0 || GetEntProp(timer, Prop_Send, "m_nSetupTimeLength") > 0)
        {
            continue;
        }
        if (AotEntRef(timer) != g_AotPdEndedTimer)
        {
            g_AotPdEndedTimer = AotEntRef(timer);
            AotTrace("aot_pd_timer", "timer=%d ended=1", timer);
            FireEntityOutput(timer, "OnFinished", timer);
        }
        return;
    }
}

// ---- The last point ----------------------------------------------------------------

void HookAotPdBank()
{
    if (!g_AotPdBankHooked)
    {
        g_AotPdBankHooked = true;
        HookEntityOutput("func_capturezone", "OnCapTeam1_PD", OnAotPdBanked);
        HookEntityOutput("func_capturezone", "OnCapTeam2_PD", OnAotPdBanked);
    }
}

// The attackers' point that would win the round is AOT's to count.
public Action OnAotPdBanked(const char[] output, int caller, int activator, float delay)
{
    int side = GetAotAttackSide();
    int logic = FindAotPdLogic();
    if (logic == -1 || GetAotMapMode() != AOT_MAPMODE_PD || !UseAotPdScoring() || !IsAotMvmGame() || !IsAotWaveRunning()
        || (StrContains(output, "Team1", false) != -1) != (side == view_as<int>(TFTeam_Red)))
    {
        return Plugin_Continue;
    }
    int score = GetAotPdScore(logic, side) + 1;
    int win = GetAotPdLogicInt(logic, "m_nMaxPoints");
    if (win <= 0 || score < win)
    {
        return Plugin_Continue;
    }
    if (!g_AotObjectiveReached)
    {
        ReachAotPdObjective(score, win, caller);
    }
    return Plugin_Handled;
}
