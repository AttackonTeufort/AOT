// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_OUTCOME_INCLUDED
    #endinput
#endif
#define _AOT_OUTCOME_INCLUDED

// AOT: what happens when the attacking side completes the map's objective.
// AotAttackersReachedObjective is the one place that decides it, for every
// kind of map and every way of getting there:
//   - "flag"  RED's intel is captured on a CTF map: by a robot
//             (CCaptureZone::Capture after its deploy animation, seen here as
//             teamplay_flag_event) or by a BLU human (bomb_deploy.inc);
//   - "bomb"  the bomb is deployed in the hatch of an mvm_ map, the same ways;
//   - "point" BLU captures the control point at RED's end of the chain on a
//             control point map: the map's own "base" point of RED, the one
//             the HUD marks with RED's base icon. Where every point starts
//             neutral RED has none, and BLU has to own them all (cp_cloak's
//             one point, cp_standin_final's three);
//   - "koth"  BLU holds the hill of a King of the Hill map until BLU's clock
//             runs out (koth_clock.inc);
//   - "cart"  the payload reaches the end of its track (the last checkpoint,
//             which is RED's base point too, becomes BLU's). In a cart race
//             every point starts neutral and RED has no base point: there it
//             is the last point on the track of BLU's own cart;
//   - "tank"  a Tank deploys its bomb on an AOT map (tank_chain.inc).
// In every mode the humans play here (defend, mixed), RED then loses the wave
// the way Mann vs. Machine does it: BLU wins the round, the round restarts,
// and TF2 restores the wave's checkpoint and fires mvm_wave_failed
// (CPopulationManager::Initialize). On an mvm_ map the map wins the round for
// BLU itself (its capture zone fires a game_round_win), so AOT only steps in
// when nothing has ended the round by the next frame.
// The map's other ways to end a round are switched off on AOT maps
// (map_rules.inc), so this is the only way a wave is lost to the objective.
// Reversed (robot_team.inc) the colors swap: RED's robots capture BLU's
// intel, take BLU's base point or hold the hill on RED's clock. The wave is
// still lost the Mann vs. Machine way, by a round won for TF2's invaders,
// which are BLU (TF_TEAM_PVE_INVADERS), so the scoreboard shows BLU winning
// a round the humans on BLU lost.
// With the humans attacking as BLU (blu_attack.inc) the map keeps its colors
// and the humans are the attackers: their completed objective wins the wave
// for them instead (WinAotAttackWave), and the wave is lost to the clock.
// A plugin (AOT_RestartWave) or an admin (sm_aot_restart_wave) can ask for the
// same lost wave, to start it again (RestartAotWave).
// Included from aot.sp.

// The objective was completed in the running wave. The round is being lost,
// so a second report in the same wave (a map relay and AOT both seeing one
// deploy) changes nothing.
bool g_AotObjectiveReached;
// The first BLU player of the last capture of each control point, from
// teamplay_point_captured, by point index; -1 when no player capped it (the
// map set the owner itself).
int g_AotPointCapper[AOT_MAX_POINTS] = { -1, ... };

void InitAotOutcome()
{
    HookEvent("teamplay_round_start", OnAotOutcomeWaveStart, EventHookMode_PostNoCopy);
    HookEvent("mvm_begin_wave", OnAotOutcomeWaveStart, EventHookMode_PostNoCopy);
    HookEvent("teamplay_flag_event", OnAotOutcomeFlagEvent);
    HookEvent("teamplay_point_captured", OnAotOutcomePointCaptured);
    HookEvent("teamplay_round_win", OnAotOutcomeRoundWin);
    // OnCapTeam2 is BLU's (team_control_point remaps the first game team to
    // 1), OnCapTeam1 RED's: the robots' when reversed.
    HookEntityOutput("team_control_point", "OnCapTeam2", OnAotPointOwnedByBlu);
    HookEntityOutput("team_control_point", "OnCapTeam1", OnAotPointOwnedByBlu);
    RegAdminCmd("sm_aot_restart_wave", Command_AotRestartWave, ADMFLAG_CHANGEMAP, "sm_aot_restart_wave: fail the running wave, so it starts again from its checkpoint");
}

// ---- The decision ---------------------------------------------------------------

// The attacking side completed the map's objective. client: the player who did
// it, or -1 (a Tank, the map). zone: the func_capturezone or
// trigger_capture_area where it happened, or -1. objective: "bomb", "flag",
// "point", "cart", "koth" or "tank".
// The capture itself is TF2's and comes first (the flag sent home, the zone's
// OnCapture that runs a map's hatch logic): a robot's through its deploy, a
// BLU human's through bomb_deploy.inc. Both report it here, and the first
// report of a wave decides.
void AotAttackersReachedObjective(int client, int zone, const char[] objective)
{
    if (!IsAotMvmGame())
    {
        return;
    }
    char mode[16];
    GetAotModeName(GetAotMode(), mode, sizeof(mode));
    if (!IsAotWaveRunning() || g_AotObjectiveReached)
    {
        // Between waves there is no wave to lose (the next wave start puts the
        // map's points back), once a wave is being lost it stays lost, and a
        // round already won (an mvm_ map's own capture zone) is not won again.
        AotTrace("aot_objective", "objective=%s client=%d zone=%d mode=%s wave=%d result=ignored reason=%s",
            objective, client, zone, mode, GetAotWave(), g_AotObjectiveReached ? "already_reached"
            : (GameRules_GetRoundState() == RoundState_TeamWin ? "round_over" : "no_wave"));
        return;
    }
    g_AotObjectiveReached = true;
    if (IsAotBluAttack())
    {
        LogMessage("AOT: BLU's humans completed the objective (%s) on %s in wave %d; they win the wave", objective, g_AotMap, GetAotWave());
        AotTrace("aot_objective", "objective=%s client=%d zone=%d mode=%s wave=%d result=blu_wins", objective, client, zone, mode, GetAotWave());
        WinAotAttackWave(objective);
        return;
    }
    LogMessage("AOT: the attackers completed the objective (%s) on %s in wave %d (%s mode); RED loses the wave", objective, g_AotMap, GetAotWave(), mode);
    AotTrace("aot_objective", "objective=%s client=%d zone=%d mode=%s wave=%d result=red_loses", objective, client, zone, mode, GetAotWave());
    RequestFrame(Frame_AotObjectiveLoss);
}

// One frame later: the map may have ended the round itself.
public void Frame_AotObjectiveLoss()
{
    if (GameRules_GetRoundState() == RoundState_TeamWin)
    {
        AotTrace("aot_wave_lost", "by=map wave=%d", GetAotWave());
        return;
    }
    if (!IsAotMvmGame() || GameRules_GetRoundState() != RoundState_RoundRunning)
    {
        return;
    }
    WinAotRoundForBlu();
}

// BLU wins the round with a full reset, as a robot capturing in Mann vs.
// Machine makes it: MvM turns that into a lost wave. False when it could not.
bool WinAotRoundForBlu()
{
    int roundWin = CreateEntityByName("game_round_win");
    if (roundWin == -1)
    {
        LogError("AOT: could not create a game_round_win on %s; the wave goes on", g_AotMap);
        return false;
    }
    DispatchKeyValue(roundWin, "TeamNum", "3");
    DispatchKeyValue(roundWin, "force_map_reset", "1");
    if (!DispatchSpawn(roundWin))
    {
        RemoveEntity(roundWin);
        LogError("AOT: could not spawn a game_round_win on %s; the wave goes on", g_AotMap);
        return false;
    }
    SetVariantInt(view_as<int>(TFTeam_Blue));
    AcceptEntityInput(roundWin, "SetTeam");
    AcceptEntityInput(roundWin, "RoundWin");
    CreateTimer(1.0, Timer_AotRemoveEntity, AotEntRef(roundWin), TIMER_FLAG_NO_MAPCHANGE);
    AotTrace("aot_wave_lost", "by=aot wave=%d", GetAotWave());
    return true;
}

// ---- A restart asked for -----------------------------------------------------------

// Fails the running wave, as the lost objective does: the same wave comes
// back with the credits and upgrades of its checkpoint. With BLU's humans
// attacking it is a lost wave too, as when their clock runs out. False when
// there is no wave to fail, or it already ends this frame.
bool RestartAotWave(const char[] by)
{
    if (!g_AotPlanned || !IsAotWaveRunning() || g_AotObjectiveReached)
    {
        return false;
    }
    g_AotObjectiveReached = true;
    LogMessage("AOT: wave %d on %s starts again (%s)", GetAotWave(), g_AotMap, by);
    AotTrace("aot_restart_wave", "wave=%d", GetAotWave());
    // A frame later, out of whatever event the caller is in.
    RequestFrame(Frame_AotObjectiveLoss);
    return true;
}

public Action Command_AotRestartWave(int client, int args)
{
    int wave = GetAotWave();
    char by[160];
    FormatEx(by, sizeof(by), "sm_aot_restart_wave by %L", client);
    if (RestartAotWave(by))
    {
        ShowActivity2(client, "[AOT] ", "Wave %d starts again.", wave);
        ReplyToCommand(client, "[AOT] Wave %d starts again from its checkpoint.", wave);
    }
    else
    {
        ReplyToCommand(client, "[AOT] No wave is running on an AOT map, so there is none to restart.");
    }
    return Plugin_Handled;
}

// ---- Events ---------------------------------------------------------------------

public void OnAotOutcomeWaveStart(Event event, const char[] name, bool dontBroadcast)
{
    g_AotObjectiveReached = false;
    for (int index = 0; index < AOT_MAX_POINTS; index++)
    {
        g_AotPointCapper[index] = -1;
    }
}

// Every round end in Mann vs. Machine, with who won: the line a test reads to
// see that a wave ended only the way AOT meant it to.
public void OnAotOutcomeRoundWin(Event event, const char[] name, bool dontBroadcast)
{
    if (!IsAotMvmGame())
    {
        return;
    }
    AotTrace("aot_round_win", "team=%d reason=%d wave=%d objective=%d", event.GetInt("team"), event.GetInt("winreason"), GetAotWave(), g_AotObjectiveReached);
}

// A flag was captured: a robot's deploy is done and TF2 ran
// CCaptureZone::Capture (bomb_deploy.inc makes a BLU human's capture the same
// way, with Mann vs. Machine off for that one touch). Read on the next frame,
// with Mann vs. Machine back on.
public void OnAotOutcomeFlagEvent(Event event, const char[] name, bool dontBroadcast)
{
    if (event.GetInt("eventtype") != AOT_FLAGEVENT_CAPTURE)
    {
        return;
    }
    int client = event.GetInt("player");
    if (!IsAotClient(client) || GetClientTeam(client) != GetAotAttackSide())
    {
        return;
    }
    // The event comes before the flag is taken off the player. The robots'
    // capture of a CTF flag is always of the defenders' intel.
    int flag = GetEntPropEnt(client, Prop_Send, "m_hItem");
    bool intel = flag > MaxClients && IsValidEntity(flag) && HasEntProp(flag, Prop_Send, "m_nType") ? IsAotRedIntel(flag) : !IsAotMvmMap();
    DataPack pack = new DataPack();
    pack.WriteCell(GetClientUserId(client));
    int zone = FindAotCaptureZone(client);
    pack.WriteCell(zone != -1 ? AotEntRef(zone) : INVALID_ENT_REFERENCE);
    pack.WriteCell(intel);
    RequestFrame(Frame_AotFlagCaptured, pack);
}

public void Frame_AotFlagCaptured(DataPack pack)
{
    pack.Reset();
    int client = GetClientOfUserId(pack.ReadCell());
    int zone = EntRefToEntIndex(pack.ReadCell());
    bool intel = pack.ReadCell();
    delete pack;
    // The capture counted towards tf_flag_caps_per_round: on an AOT map only
    // AOT ends the round for it.
    if (AreAotMapRulesWanted())
    {
        ResetAotFlagCaptures();
    }
    AotAttackersReachedObjective(client > 0 ? client : -1, zone != INVALID_ENT_REFERENCE ? zone : -1, intel ? "flag" : "bomb");
}

public void OnAotOutcomePointCaptured(Event event, const char[] name, bool dontBroadcast)
{
    int index = event.GetInt("cp");
    if (index < 0 || index >= AOT_MAX_POINTS || event.GetInt("team") != GetAotAttackSide())
    {
        return;
    }
    // One character per capping player, each a client index.
    char cappers[MAXPLAYERS + 1];
    event.GetString("cappers", cappers, sizeof(cappers));
    int capper = cappers[0];
    g_AotPointCapper[index] = capper > 0 ? capper : -1;
}

// A control point became the attacking side's (BLU's, or RED's when
// reversed): by players, or by the map (a payload's last checkpoint is set by
// a trigger). Only the defenders' base point is the objective, or the end of
// the attackers' track in a cart race, or all points together on a control
// point map without a base point.
// Its capture event comes later in the same call, so the capper is read a
// frame later. Everything that asks the game rules waits for that frame too:
// BLU's own points fire this while the map's entities spawn, before SourceMod
// can reach the game rules (Badlands, Foundry).
public void OnAotPointOwnedByBlu(const char[] output, int caller, int activator, float delay)
{
    if (g_AotResettingPoints || !IsAotThing(caller))
    {
        return;
    }
    int index = GetEntProp(caller, Prop_Data, "m_iPointIndex");
    if (index >= 0 && index < AOT_MAX_POINTS)
    {
        g_AotPointCapper[index] = -1;
    }
    RequestFrame(Frame_AotPointOwnedByBlu, AotEntRef(caller));
}

public void Frame_AotPointOwnedByBlu(any ref)
{
    int point = EntRefToEntIndex(ref);
    if (point == INVALID_ENT_REFERENCE || !AreAotMapRulesWanted() || GetEntProp(point, Prop_Send, "m_iTeamNum") != GetAotAttackSide())
    {
        return;
    }
    int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
    if (!IsAotGoalPoint(index) && (GetAotGoalPointIndex() != -1 || !HasAotAttackSideEveryPoint()))
    {
        return;
    }
    int client = index >= 0 && index < AOT_MAX_POINTS ? g_AotPointCapper[index] : -1;
    if (!IsAotClient(client))
    {
        client = -1;
    }
    char objective[8];
    GetAotPointObjective(objective, sizeof(objective));
    AotAttackersReachedObjective(client, FindAotCaptureArea(point), objective);
}

// ---- The map's objective ----------------------------------------------------------

// The control point the attackers must take: the one at the defenders' end
// of the chain (RED's, or BLU's when reversed), which TF2 itself works out
// from the points' default owners and indexes
// (CTeamControlPointMaster::GetBaseControlPoint) and shows with that team's
// base icon. -1 when the map has none, and on a King of the Hill map, where
// taking the hill only starts BLU's clock (koth_clock.inc).
int GetAotGoalPointIndex()
{
    int resource = GetAotObjectiveResource();
    if (resource == -1 || IsAotKothMap())
    {
        return -1;
    }
    return GetEntProp(resource, Prop_Send, "m_iBaseControlPoints", _, GetAotDefendTeam());
}

// The point that completes the objective: the one above, or in a cart race
// the last point on the track of a cart of the attackers. Each stage of a
// race (Pipeline, Nightfall) has its own. It does not ask which watcher is
// on: a map can switch it off as the cart arrives.
bool IsAotGoalPoint(int index)
{
    int goal = GetAotGoalPointIndex();
    if (goal != -1 || GetAotMapMode() != AOT_MAPMODE_RACE)
    {
        return goal != -1 && index == goal;
    }
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (GetEntProp(watcher, Prop_Send, "m_iTeamNum") == GetAotAttackSide() && GetAotWatcherLastPoint(watcher) == index)
        {
            return true;
        }
    }
    return false;
}

// The index of the last control point on this watcher's track, or -1.
int GetAotWatcherLastPoint(int watcher)
{
    char field[32];
    char name[64];
    for (int link = AOT_TANK_WATCHER_LINKS - 1; link >= 0; link--)
    {
        FormatEx(field, sizeof(field), "m_iszLinkedCPs[%d]", link);
        if (!HasEntProp(watcher, Prop_Data, field))
        {
            continue;
        }
        GetEntPropString(watcher, Prop_Data, field, name, sizeof(name));
        int point = name[0] != '\0' ? FindAotEntityByName(name, "team_control_point") : -1;
        if (point != -1)
        {
            return GetEntProp(point, Prop_Data, "m_iPointIndex");
        }
    }
    return -1;
}

// The attackers own every point of a control point map, which is how TF2
// itself decides one whose defenders start with no point. Not on Versus Saxton
// Hale and Zombie Infection maps, or in a mode with its own goal (Arena,
// Player Destruction, a cart race): their neutral points are no objective here.
bool HasAotAttackSideEveryPoint()
{
    if (GetAotMapMode() != AOT_MAPMODE_CP || GetAotMapVariants() & (AOT_MAPVARIANT_VSH | AOT_MAPVARIANT_ZI))
    {
        return false;
    }
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        if (GetEntProp(point, Prop_Send, "m_iTeamNum") != GetAotAttackSide())
        {
            return false;
        }
    }
    return true;
}

void GetAotPointObjective(char[] objective, int maxlen)
{
    strcopy(objective, maxlen, IsAotCartRound() ? "cart" : "point");
}

// The trigger_capture_area that captures this point, or -1.
int FindAotCaptureArea(int point)
{
    char pointName[64];
    char areaPoint[64];
    GetEntPropString(point, Prop_Data, "m_iName", pointName, sizeof(pointName));
    int area = -1;
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
    {
        FindAotAreaPoint(area, areaPoint, sizeof(areaPoint));
        if (pointName[0] != '\0' && StrEqual(areaPoint, pointName))
        {
            return area;
        }
    }
    return -1;
}

// The capture zone of the client's team nearest to the client, or -1.
int FindAotCaptureZone(int client)
{
    float origin[3];
    GetClientAbsOrigin(client, origin);
    int team = GetClientTeam(client);
    int best = -1;
    float bestGap = -1.0;
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        int zoneTeam = GetEntProp(zone, Prop_Send, "m_iTeamNum");
        if (zoneTeam != team && zoneTeam != 0)
        {
            continue;
        }
        float center[3];
        float mins[3];
        float maxs[3];
        GetEntPropVector(zone, Prop_Data, "m_vecAbsOrigin", center);
        GetEntPropVector(zone, Prop_Send, "m_vecMins", mins);
        GetEntPropVector(zone, Prop_Send, "m_vecMaxs", maxs);
        for (int axis = 0; axis < 3; axis++)
        {
            center[axis] += (mins[axis] + maxs[axis]) * 0.5;
        }
        float gap = GetVectorDistance(origin, center);
        if (bestGap < 0.0 || gap < bestGap)
        {
            bestGap = gap;
            best = zone;
        }
    }
    return best;
}
