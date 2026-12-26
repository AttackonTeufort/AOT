// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MAP_MODE_ROUND_INCLUDED
    #endinput
#endif
#define _AOT_MAP_MODE_ROUND_INCLUDED

// AOT: each round start checks the round against the mode read at map load
// (map_mode.inc). A map in stages plays one team_control_point_round at a
// time (Dustbowl, Gold Rush, Pipeline), an arena map starts a round for each
// life, and a stage can bring its own carts and points. The round's own
// entities decide what it plays within the map's kind:
//   - a map with a cart: Payload Race while carts of both teams are on, as in
//     each stage of Pipeline, else Payload;
//   - a map with a cart and, in this round, no cart but points to stand on:
//     the control point part of a mixed map (cppl_gavle's first stage), read
//     from its points as below. IsAotCartRound tells every part of AOT;
//   - a map with control points (not King of the Hill): the points of the
//     round being played and their first owners, as at map load.
// Flags are left out: AOT's bomb is one, and it is no part of the map. The
// line is logged at the first round and whenever it changes:
//   AOT: <map> round <n>: plays <mode>[, stage <s> of <c> (<round>)] (<points>
//        points in play, <r> owned by RED and <b> by BLU, <carts> carts on
//        (<r> RED, <b> BLU, <n> of no team)); the map plays <mode>
// Most payload maps give their watcher no team (payload_watcher.inc): those
// carts count too, and only a cart of each team makes a race.
// Included from map_mode.inc, after its globals.

// The round's entities are read this long after its start: TF2 sets the
// round's points and carts up in that frame.
#define AOT_MODE_ROUND_DELAY 0.5
// A map can turn its cart on later than that: pl_chilly and pl_terror_event
// pick the cart's track first and enable its watcher 1 to 1.2 seconds into the
// round. A round of a cart map with no cart on is read once more after this.
#define AOT_MODE_CART_DELAY 1.5
// TF2's MAX_CONTROL_POINTS: the size of m_bInMiniRound.
#define AOT_MODE_ROUND_POINTS 8

int g_AotModeRounds;
int g_AotRoundMode = AOT_MAPMODE_UNKNOWN;
int g_AotRoundStage = -1;
int g_AotRoundStages;
char g_AotRoundLine[256];
// The control point part of a map that has a cart too.
bool g_AotPointRound;
float g_NextAotPointRoundAt;

// From OnPluginStart (modes.inc).
void InitAotMapModeRound()
{
    HookEvent("teamplay_round_start", OnAotMapModeRoundStart, EventHookMode_PostNoCopy);
}

// Every map (ForgetAotMapMode).
void ResetAotMapModeRound()
{
    g_AotModeRounds = 0;
    g_AotRoundMode = AOT_MAPMODE_UNKNOWN;
    g_AotRoundStage = -1;
    g_AotRoundStages = 0;
    g_AotRoundLine[0] = '\0';
    g_AotPointRound = false;
    g_NextAotPointRoundAt = 0.0;
}

public void OnAotMapModeRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    CreateTimer(AOT_MODE_ROUND_DELAY, Timer_AotMapModeRound, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_AotMapModeRound(Handle timer)
{
    g_AotModeRounds++;
    int carts = CheckAotMapModeRound();
    if (carts == 0 && (g_AotMapMode == AOT_MAPMODE_PAYLOAD || g_AotMapMode == AOT_MAPMODE_RACE))
    {
        CreateTimer(AOT_MODE_CART_DELAY, Timer_AotMapModeCarts, g_AotModeRounds, TIMER_FLAG_NO_MAPCHANGE);
    }
    return Plugin_Stop;
}

// The same round again, unless the next one has been read since.
public Action Timer_AotMapModeCarts(Handle timer, int round)
{
    if (round == g_AotModeRounds)
    {
        CheckAotMapModeRound();
    }
    return Plugin_Stop;
}

// On the shared tick (payload_hud.inc): a map that brings its cart on in the
// middle of a round goes on as the payload part.
void TickAotPointRound()
{
    if (g_AotPointRound && AotDue(g_NextAotPointRoundAt, 1.0) && CountAotLiveCarts() > 0)
    {
        CheckAotMapModeRound();
    }
}

// Where the watcher's track begins; empty on a watcher that follows no track.
void GetAotWatcherStart(int entity, char[] node, int maxlen)
{
    node[0] = '\0';
    if (HasEntProp(entity, Prop_Data, "m_iszStartNode"))
    {
        GetEntPropString(entity, Prop_Data, "m_iszStartNode", node, maxlen);
    }
}

// The watcher follows a cart (map_mode.inc).
bool IsAotCartWatcher(int watcher)
{
    char node[64];
    GetAotWatcherStart(watcher, node, sizeof(node));
    return node[0] != '\0';
}

// The carts that are on, of every team.
int CountAotLiveCarts()
{
    int carts;
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        carts += !GetAotEntInt(watcher, "m_bDisabled") && IsAotCartWatcher(watcher) ? 1 : 0;
    }
    return carts;
}

// The point is taken by standing on it: its capture area does not ride a cart.
bool IsAotStandingPoint(int point)
{
    int area = FindAotCaptureArea(point);
    return area != -1 && GetEntPropEnt(area, Prop_Data, "m_hMoveParent") == -1;
}

// The mode of the round being played; the map's before its first round.
stock int GetAotRoundMode()
{
    return g_AotRoundMode;
}

// The stage being played, from 0; -1 on a map without stages.
stock int GetAotMapStage()
{
    return g_AotRoundStage;
}

// The map's stages: its enabled rounds, 0 or 1 without stages.
stock int GetAotMapStages()
{
    return g_AotRoundStages;
}

// Reads the round being played; returns how many carts are on.
int CheckAotMapModeRound()
{
    GetAotMapMode();
    int mapMode = g_AotMapMode;
    int redCarts;
    int bluCarts;
    int otherCarts;
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (GetAotEntInt(watcher, "m_bDisabled") || !IsAotCartWatcher(watcher))
        {
            continue;
        }
        int team = GetAotEntInt(watcher, "m_iTeamNum");
        redCarts += team == view_as<int>(TFTeam_Red) ? 1 : 0;
        bluCarts += team == view_as<int>(TFTeam_Blue) ? 1 : 0;
        otherCarts += team != view_as<int>(TFTeam_Red) && team != view_as<int>(TFTeam_Blue) ? 1 : 0;
    }
    int points;
    int redPoints;
    int bluPoints;
    int standing;
    char stageName[64];
    CountAotRoundPoints(points, redPoints, bluPoints, standing, stageName, sizeof(stageName));
    int mode = mapMode;
    bool cartMap = mapMode == AOT_MAPMODE_PAYLOAD || mapMode == AOT_MAPMODE_RACE;
    g_AotPointRound = cartMap && redCarts + bluCarts + otherCarts == 0 && points > 0 && standing == points;
    if (g_AotPointRound)
    {
        mode = DecideAotPointMode(false, redPoints, bluPoints, g_AotMapCounts.rounds);
    }
    else if (cartMap && redCarts + bluCarts > 0)
    {
        bool race = g_AotMapCounts.multipleEscort || (redCarts > 0 && bluCarts > 0);
        mode = race ? AOT_MAPMODE_RACE : AOT_MAPMODE_PAYLOAD;
    }
    else if ((mapMode == AOT_MAPMODE_AD || mapMode == AOT_MAPMODE_CP || mapMode == AOT_MAPMODE_TC) && points > 0)
    {
        mode = DecideAotPointMode(false, redPoints, bluPoints, g_AotMapCounts.rounds);
    }
    g_AotRoundMode = mode;
    char modeName[32];
    char mapModeName[32];
    char stage[96];
    GetAotMapModeName(mode, modeName, sizeof(modeName));
    GetAotMapModeName(mapMode, mapModeName, sizeof(mapModeName));
    stage[0] = '\0';
    if (g_AotRoundStage != -1)
    {
        FormatEx(stage, sizeof(stage), ", stage %d of %d (%s)", g_AotRoundStage + 1, g_AotRoundStages, stageName);
    }
    char line[256];
    FormatEx(line, sizeof(line), "plays %s%s (%d points in play, %d owned by RED and %d by BLU, %d carts on (%d RED, %d BLU, %d of no team)); the map plays %s",
        modeName, stage, points, redPoints, bluPoints, redCarts + bluCarts + otherCarts, redCarts, bluCarts, otherCarts, mapModeName);
    AotTrace("map_mode_round", "map=%s round=%d mode=%d map_mode=%d stage=%d stages=%d points=%d red_carts=%d blu_carts=%d other_carts=%d",
        g_AotMap, g_AotModeRounds, mode, mapMode, g_AotRoundStage + 1, g_AotRoundStages, points, redCarts, bluCarts, otherCarts);
    if (!StrEqual(line, g_AotRoundLine))
    {
        strcopy(g_AotRoundLine, sizeof(g_AotRoundLine), line);
        LogMessage("AOT: %s round %d: %s", g_AotMap, g_AotModeRounds, line);
    }
    UpdateAotObjective();
    return redCarts + bluCarts + otherCarts;
}

// The control points of the round being played (all of them on a map without
// rounds), AOT's own left out, and which stage that round is.
// standing: how many are taken by standing on them.
void CountAotRoundPoints(int &points, int &redPoints, int &bluPoints, int &standing, char[] stageName, int maxlen)
{
    int resource = GetAotObjectiveResource();
    bool mini = resource != -1 && GetEntProp(resource, Prop_Send, "m_bPlayingMiniRounds") != 0;
    int stagePoint = -1;
    int point = -1;
    char name[64];
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
        if (StrEqual(name, AOT_MARKER_NAME) || StrEqual(name, "aot_logic"))
        {
            continue;
        }
        int index = GetAotEntInt(point, "m_iPointIndex");
        if (mini && (index < 0 || index >= AOT_MODE_ROUND_POINTS || !GetEntProp(resource, Prop_Send, "m_bInMiniRound", _, index)))
        {
            continue;
        }
        points++;
        standing += IsAotStandingPoint(point) ? 1 : 0;
        int owner = GetAotEntInt(point, "m_iDefaultOwner");
        redPoints += owner == view_as<int>(TFTeam_Red) ? 1 : 0;
        bluPoints += owner == view_as<int>(TFTeam_Blue) ? 1 : 0;
        stagePoint = stagePoint == -1 ? point : stagePoint;
    }
    FindAotRoundStage(mini ? stagePoint : -1, stageName, maxlen);
}

// The enabled rounds of the map, and the place by priority (TF2 plays the
// highest first) of the one holding this point.
void FindAotRoundStage(int point, char[] stageName, int maxlen)
{
    g_AotRoundStages = 0;
    g_AotRoundStage = -1;
    strcopy(stageName, maxlen, "none");
    char pointName[64];
    pointName[0] = '\0';
    if (point != -1)
    {
        GetEntPropString(point, Prop_Data, "m_iName", pointName, sizeof(pointName));
    }
    int played = -1;
    int round = -1;
    char names[256];
    char padded[258];
    char wanted[70];
    FormatEx(wanted, sizeof(wanted), " %s ", pointName);
    while ((round = FindEntityByClassname(round, "team_control_point_round")) != -1)
    {
        if (GetAotEntInt(round, "m_bDisabled"))
        {
            continue;
        }
        g_AotRoundStages++;
        GetEntPropString(round, Prop_Data, "m_iszCPNames", names, sizeof(names));
        FormatEx(padded, sizeof(padded), " %s ", names);
        if (played == -1 && pointName[0] != '\0' && StrContains(padded, wanted, false) != -1)
        {
            played = round;
        }
    }
    if (played == -1 || g_AotRoundStages < 2)
    {
        return;
    }
    GetEntPropString(played, Prop_Data, "m_iName", stageName, maxlen);
    int priority = GetAotEntInt(played, "m_nPriority");
    g_AotRoundStage = 0;
    round = -1;
    while ((round = FindEntityByClassname(round, "team_control_point_round")) != -1)
    {
        if (round != played && !GetAotEntInt(round, "m_bDisabled") && GetAotEntInt(round, "m_nPriority") > priority)
        {
            g_AotRoundStage++;
        }
    }
}
