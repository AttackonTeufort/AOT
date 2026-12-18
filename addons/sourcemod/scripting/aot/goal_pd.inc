// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_PD_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_PD_INCLUDED

// Player Destruction (#71): robots collect the pickups dropped by killed
// players and bank them at the capture zone.
// The official mode (Valve's tf_logic_player_destruction): a killed player
// drops a pickup, an item_teamflag of the Player Destruction type worth the
// points the player carried and one more. Whoever walks over one carries its
// points; a carrier who stands in an open capture zone (func_capturezone, which
// the map opens and closes) banks them one at a time into the team's score,
// and the logic's win score (m_nMaxPoints, from min_points and
// points_per_player) wins the round.
// What AOT does here, with the robots attacking:
//   - the marker (objective.inc) goes on the loose pickup nearest to a robot,
//     so they walk over it: in Mann vs. Machine a player of the robots' side
//     picks any flag up by touch (bomb_pickup.inc). A pickup no robot gets
//     nearer to for AOT_PD_GIVE_UP seconds (out of their reach) is left;
//   - while the zone is open and a robot carries points, the marker goes on
//     the zone instead, so the other robots come to guard the banking;
//   - the capture zones are the robots' side's: TF2's robot carrying a flag
//     walks to its own team's zone (CTFBot::GetFlagCaptureZone), and a pd_
//     zone belongs to no team;
//   - in Mann vs. Machine a zone never captures on a touch (CCaptureZone::
//     ShimTouch), so a carrier would bank nothing. For the one touch of an
//     open zone by a carrier of the attacking side the mode is off, as for a
//     BLU human's deploy (bomb_capture.inc), and TF2 banks as on any pd_ map:
//     the zone's own delay between points, the score outputs, the HUD. A
//     banked point is no captured bomb, so its flag event is not passed on;
//   - the attackers' score reaching the win score is the attackers' objective
//     (AotAttackersReachedObjective, "pd"): the wave is lost. Every wave
//     starts from zero, and the defenders' score stays at zero: RED never wins
//     a round in Mann vs. Machine (map_rules.inc), and RED picks no flag up
//     there (bomb_pickup.inc).
// With the humans attacking as BLU (blu_attack.inc) the pickups are theirs to
// bank, their score reaching the win score wins them the wave, and the robots
// guard the open zone.
// Owned by the Player Destruction helper. Called from mode_goals.inc only on
// this mode. Included from aot.sp, after outcome.inc.

#define AOT_PD_LOGIC "tf_logic_player_destruction"
#define AOT_PD_MAX_ZONES 8
// The objective's name for outcome.inc.
#define AOT_PD_OBJECTIVE "pd"

// Capture zones whose touch is hooked, as entity references.
int g_AotPdZones[AOT_PD_MAX_ZONES] = {INVALID_ENT_REFERENCE, ...};
// The carrier whose zone touch runs with Mann vs. Machine off right now.
int g_AotPdBanker = -1;
bool g_AotPdEventHooked;
// A wave ran at the last tick: the next wave start sets the scores to zero.
bool g_AotPdWaveRan;
int g_AotPdTracedScore = -1;
float g_NextAotPdTraceAt;
// What the robots' goal was last put on: "pickup", "zone", or "" (a player).
char g_AotPdGoalWhat[8];

// ---- The logic and its scores ------------------------------------------------------

int FindAotPdLogic()
{
    return FindEntityByClassname(-1, AOT_PD_LOGIC);
}

int GetAotPdLogicInt(int logic, const char[] prop)
{
    return HasEntProp(logic, Prop_Send, prop) ? GetEntProp(logic, Prop_Send, prop) : 0;
}

void SetAotPdLogicInt(int logic, const char[] prop, int value)
{
    if (HasEntProp(logic, Prop_Send, prop) && GetEntProp(logic, Prop_Send, prop) != value)
    {
        SetEntProp(logic, Prop_Send, prop, value);
    }
}

// A team's score: the one on the HUD, or the one it counts up to when higher.
int GetAotPdScore(int logic, int team)
{
    bool red = team == view_as<int>(TFTeam_Red);
    int score = GetAotPdLogicInt(logic, red ? "m_nRedScore" : "m_nBlueScore");
    int target = GetAotPdLogicInt(logic, red ? "m_nRedTargetPoints" : "m_nBlueTargetPoints");
    return target > score ? target : score;
}

void SetAotPdScore(int logic, int team, int score)
{
    bool red = team == view_as<int>(TFTeam_Red);
    SetAotPdLogicInt(logic, red ? "m_nRedScore" : "m_nBlueScore", score);
    SetAotPdLogicInt(logic, red ? "m_nRedTargetPoints" : "m_nBlueTargetPoints", score);
}

// ---- Capture zones -----------------------------------------------------------------

bool IsAotPdZoneOpen(int zone, int team)
{
    int zoneTeam = GetEntProp(zone, Prop_Send, "m_iTeamNum");
    return !GetEntProp(zone, Prop_Data, "m_bDisabled") && (zoneTeam == 0 || zoneTeam == team);
}

// The open zone nearest to a carrier of the team (else to a robot), on the
// floor, or -1.
int FindAotPdOpenZone(int team, float origin[3])
{
    int best = -1;
    float bestGap = -1.0;
    float center[3];
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        if (!IsAotPdZoneOpen(zone, team))
        {
            continue;
        }
        GetAotEntityCenter(zone, center);
        float gap = GetAotPdCarrierGap(team, center);
        if (gap < 0.0)
        {
            gap = GetAotPdRobotGap(center, true);
        }
        if (best == -1 || (gap >= 0.0 && (bestGap < 0.0 || gap < bestGap)))
        {
            best = zone;
            bestGap = gap;
            origin = center;
        }
    }
    if (best != -1)
    {
        DropAotGoalToGround(origin);
    }
    return best;
}

// Every zone becomes the attacking side's, and its touch is hooked once.
void KeepAotPdZones()
{
    int side = GetAotAttackSide();
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        int team = GetEntProp(zone, Prop_Send, "m_iTeamNum");
        if (team != side)
        {
            SetEntProp(zone, Prop_Send, "m_iTeamNum", side);
            AotTrace("aot_pd_zone", "zone=%d team=%d now=%d open=%d", zone, team, side, !GetEntProp(zone, Prop_Data, "m_bDisabled"));
        }
        HookAotPdZone(zone);
    }
}

void HookAotPdZone(int zone)
{
    int ref = AotEntRef(zone);
    int slot = -1;
    for (int index = 0; index < AOT_PD_MAX_ZONES; index++)
    {
        if (g_AotPdZones[index] == ref)
        {
            return;
        }
        if (slot == -1 && EntRefToEntIndex(g_AotPdZones[index]) == INVALID_ENT_REFERENCE)
        {
            slot = index;
        }
    }
    if (slot == -1)
    {
        return;
    }
    g_AotPdZones[slot] = ref;
    SDKHook(zone, SDKHook_Touch, OnAotPdZoneTouch);
    SDKHook(zone, SDKHook_TouchPost, OnAotPdZoneTouchPost);
}

// Before the zone's own touch: a carrier of the attacking side in an open zone
// during a wave banks, with Mann vs. Machine off for this touch.
public Action OnAotPdZoneTouch(int zone, int other)
{
    if (!IsAotClient(other) || g_AotPdBanker != -1 || !g_AotRuntime || GetClientTeam(other) != GetAotAttackSide()
        || GetAotPdCarried(other) == -1 || !IsAotPdZoneOpen(zone, GetAotAttackSide()) || !IsAotWaveRunning())
    {
        return Plugin_Continue;
    }
    g_AotPdBanker = other;
    GameRules_SetProp("m_bPlayingMannVsMachine", 0);
    return Plugin_Continue;
}

public void OnAotPdZoneTouchPost(int zone, int other)
{
    if (g_AotPdBanker != -1 && other == g_AotPdBanker)
    {
        GuardAotPdMode();
    }
}

// The mode is never left off past a touch.
void GuardAotPdMode()
{
    if (g_AotPdBanker != -1)
    {
        g_AotPdBanker = -1;
        GameRules_SetProp("m_bPlayingMannVsMachine", 1);
    }
}

// A banked point is no flag capture: outcome.inc would read it as a deployed
// bomb and lose the wave at the first point.
public Action OnAotPdFlagEvent(Event event, const char[] name, bool dontBroadcast)
{
    if (event.GetInt("eventtype") != AOT_FLAGEVENT_CAPTURE || GetAotMapMode() != AOT_MAPMODE_PD)
    {
        return Plugin_Continue;
    }
    int client = event.GetInt("player");
    if (!IsAotClient(client) || GetAotPdCarried(client) == -1)
    {
        return Plugin_Continue;
    }
    AotTrace("aot_pd_bank_event", "client=%d banking=%d", client, g_AotPdBanker == client);
    return Plugin_Handled;
}

// ---- The goal ----------------------------------------------------------------------

// Where the robots' marker goes on this mode and what it is. False hands the
// robots back to the usual goal (robot_goal.inc): a RED player, whose death
// drops more pickups.
bool FindAotPdGoal(float origin[3], char[] kind, int maxlen)
{
    if (FindAotPdLogic() == -1)
    {
        return false;
    }
    int side = GetAotAttackSide();
    bool zoneFirst = IsAotBluAttack() || CountAotPdCarriers(side) > 0;
    if (zoneFirst && FindAotPdOpenZone(side, origin) != -1)
    {
        strcopy(kind, maxlen, "zone");
        SetAotPdGoalWhat("zone");
        return true;
    }
    if (!IsAotBluAttack() && FindAotPdPickup(origin) != -1)
    {
        origin[2] += 16.0;
        DropAotGoalToGround(origin);
        strcopy(kind, maxlen, "pickup");
        SetAotPdGoalWhat("pickup");
        return true;
    }
    SetAotPdGoalWhat("");
    return false;
}

void SetAotPdGoalWhat(const char[] what)
{
    if (!StrEqual(what, g_AotPdGoalWhat))
    {
        strcopy(g_AotPdGoalWhat, sizeof(g_AotPdGoalWhat), what);
        AotTrace("aot_pd_goal", "goal=%s carriers=%d", what[0] != '\0' ? what : "player", CountAotPdCarriers(GetAotAttackSide()));
    }
}

// ---- The tick ----------------------------------------------------------------------

// Every AOT tick (0.5 s) while this mode's map runs: objective state, wave loss.
void TickAotPd()
{
    GuardAotPdMode();
    if (!g_AotRuntime || !IsAotMvmGame())
    {
        return;
    }
    int logic = FindAotPdLogic();
    if (logic == -1)
    {
        return;
    }
    if (!g_AotPdEventHooked)
    {
        g_AotPdEventHooked = true;
        HookEvent("teamplay_flag_event", OnAotPdFlagEvent, EventHookMode_Pre);
    }
    KeepAotPdZones();
    // The defenders' points never count: their win would only lose the wave.
    SetAotPdScore(logic, GetAotDefendTeam(), 0);
    bool running = IsAotWaveRunning();
    if (running && !g_AotPdWaveRan)
    {
        StartAotPdWave(logic);
    }
    g_AotPdWaveRan = running;
    if (!running)
    {
        return;
    }
    int side = GetAotAttackSide();
    int score = GetAotPdScore(logic, side);
    int win = GetAotPdLogicInt(logic, "m_nMaxPoints");
    TraceAotPd(score, win);
    if (win <= 0 || score < win || g_AotObjectiveReached)
    {
        return;
    }
    LogMessage("AOT: %s banked %d of %d Player Destruction points on %s in wave %d", side == view_as<int>(TFTeam_Red) ? "RED" : "BLU", score, win, g_AotMap, GetAotWave());
    float origin[3];
    AotAttackersReachedObjective(-1, FindAotPdOpenZone(side, origin), AOT_PD_OBJECTIVE);
}

// A wave starts: both scores from zero, as the round's own start has them.
void StartAotPdWave(int logic)
{
    int side = GetAotAttackSide();
    int had = GetAotPdScore(logic, side);
    SetAotPdScore(logic, side, 0);
    g_AotPdTarget = INVALID_ENT_REFERENCE;
    g_AotPdTracedScore = -1;
    AotTrace("aot_pd_wave", "wave=%d had=%d max=%d", GetAotWave(), had, GetAotPdLogicInt(logic, "m_nMaxPoints"));
}

// For a test: the score as it changes, and the state every 5 s.
void TraceAotPd(int score, int win)
{
    bool due = AotDue(g_NextAotPdTraceAt, 5.0);
    if (score == g_AotPdTracedScore && !due)
    {
        return;
    }
    g_AotPdTracedScore = score;
    int side = GetAotAttackSide();
    int loose;
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        if (IsAotPdLoose(flag))
        {
            loose++;
        }
    }
    int open;
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        if (IsAotPdZoneOpen(zone, side))
        {
            open++;
        }
    }
    AotTrace("aot_pd", "wave=%d score=%d max=%d loose=%d carriers=%d open_zones=%d goal=%s", GetAotWave(), score, win, loose,
        CountAotPdCarriers(side), open, g_AotPdGoalWhat[0] != '\0' ? g_AotPdGoalWhat : "player");
}

// Map end: forget everything this mode kept.
void ResetAotPd()
{
    GuardAotPdMode();
    g_AotPdTarget = INVALID_ENT_REFERENCE;
    g_AotPdWaveRan = false;
    g_AotPdTracedScore = -1;
    g_NextAotPdTraceAt = 0.0;
    g_AotPdGoalWhat[0] = '\0';
    g_AotPdNextSkip = 0;
    for (int index = 0; index < AOT_PD_MAX_SKIPPED; index++)
    {
        g_AotPdSkipped[index] = INVALID_ENT_REFERENCE;
    }
    for (int index = 0; index < AOT_PD_MAX_ZONES; index++)
    {
        g_AotPdZones[index] = INVALID_ENT_REFERENCE;
    }
}
