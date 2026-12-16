// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ATTACK_REPLAY_INCLUDED
    #endinput
#endif
#define _AOT_ATTACK_REPLAY_INCLUDED

// AOT: a later stage of a map, as BLU finds it in a normal match.
// TF2 starts any stage it is asked for (attack_stages.inc), but a map expects
// the stages before it to have been played: their captures opened the gates
// and spawn rooms, switched the payload's watcher and checkpoints over, and
// moved the cart to the next track. A round restart puts all of that back to
// the first stage. So after the round start of a later stage, between waves:
//   - the map's own outputs of each earlier stage fire again, in order: on a
//     payload map the OnPass of the checkpoints' track nodes, on a control
//     point map the OnCapTeam2 of the capture areas, and the rounds' own
//     OnWonByTeam2. The map does the rest with its own relays;
//   - then the cart is put on the first node of this stage's track;
//   - for as long as those relays take (Goldrush's end after 15 seconds), the
//     watcher and the cart's capture area are held on this stage;
//   - TF2 changes a point's owner only in a running round, so the earlier
//     points become BLU's when the wave begins (map_rules.inc), before BLU's
//     time starts (attack_timer.inc): no time is added for them;
//   - the setup's end opens the gates of one stage on some maps, and hands
//     the output on to the next stage's relay. It fires once more for each
//     earlier stage.
// Included from aot.sp.

#define AOT_REPLAY_STEP 0.5
// The relays stop and start the cart up to a second after a checkpoint.
#define AOT_REPLAY_CART_DELAY 1.5
// The longest a checkpoint's relays take.
#define AOT_REPLAY_HOLD 17.0
#define AOT_REPLAY_WAVE_HOLD 4.0
#define AOT_REPLAY_GATES_DELAY 2.2
#define AOT_REPLAY_GATES_STEP 1.2
// MAX_CONTROL_POINTS in the SDK: a watcher's linked track nodes and points.
#define AOT_WATCHER_LINKS 8

static const char g_AotReplayOutputs[][] = { "OnPass", "OnCapTeam2", "OnWonByTeam2", "OnSetupFinished" };

// What is still to fire: [time, output, entity reference].
ArrayList g_AotReplay;
// When the cart goes to this stage's track, and until when the stage is held.
float g_AotReplayCartAt;
float g_AotStageHoldUntil;
// The earlier stages' points are set once more after the wave's first moments.
bool g_AotStagePointsDue;

void InitAotStageReplay()
{
    g_AotReplay = new ArrayList(3);
    HookEvent("teamplay_point_captured", OnAotStagePointsQuiet, EventHookMode_Pre);
    HookEvent("teamplay_broadcast_audio", OnAotStagePointsQuiet, EventHookMode_Pre);
}

void ClearAotStageReplay()
{
    if (g_AotReplay != null)
    {
        g_AotReplay.Clear();
    }
    g_AotReplayCartAt = 0.0;
    g_AotStageHoldUntil = 0.0;
    g_AotStagePointsDue = false;
}

// A point AOT hands to its owner at a wave start is no capture to the players.
public Action OnAotStagePointsQuiet(Event event, const char[] name, bool dontBroadcast)
{
    if (g_AotResettingPoints)
    {
        event.BroadcastDisabled = true;
    }
    return Plugin_Continue;
}

// ---- The earlier stages ---------------------------------------------------------------

// The round of a later stage started (attack_stages.inc).
void StartAotStageReplay()
{
    float at = GetGameTime();
    for (int stage = 0; stage < g_AotStage; stage++)
    {
        int watcher = FindAotStageWatcher(stage);
        if (watcher != -1)
        {
            at = QueueAotTrackReplay(watcher, at);
        }
        else
        {
            at = QueueAotAreaReplay(stage, at);
        }
        QueueAotReplay(at, 2, EntRefToEntIndex(g_AotStageRounds[stage]));
    }
    g_AotReplayCartAt = at + AOT_REPLAY_CART_DELAY;
    g_AotStageHoldUntil = at + AOT_REPLAY_HOLD;
    AotTrace("aot_stage_replay", "stage=%d outputs=%d", g_AotStage + 1, g_AotReplay.Length);
}

void QueueAotReplay(float at, int output, int entity)
{
    if (!IsAotThing(entity))
    {
        return;
    }
    any row[3];
    row[0] = at;
    row[1] = output;
    row[2] = AotEntRef(entity);
    g_AotReplay.PushArray(row);
}

float QueueAotTrackReplay(int watcher, float at)
{
    char node[64];
    for (int link = 0; link < AOT_WATCHER_LINKS; link++)
    {
        GetAotWatcherLink(watcher, "m_iszLinkedPathTracks", link, node, sizeof(node));
        int track = node[0] != '\0' ? FindAotEntityByName(node, "path_track") : -1;
        if (track != -1)
        {
            QueueAotReplay(at, 0, track);
            at += AOT_REPLAY_STEP;
        }
    }
    return at;
}

// In the order of the stage's points.
float QueueAotAreaReplay(int stage, float at)
{
    char name[64];
    for (int index = 0; index < AOT_MAX_POINTS; index++)
    {
        int point = -1;
        while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
        {
            GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
            if (GetEntProp(point, Prop_Data, "m_iPointIndex") != index || !IsAotStagePoint(stage, name))
            {
                continue;
            }
            int area = FindAotCaptureArea(point);
            if (area != -1)
            {
                QueueAotReplay(at, 1, area);
                at += AOT_REPLAY_STEP;
            }
        }
    }
    return at;
}

void GetAotWatcherLink(int watcher, const char[] field, int link, char[] value, int maxlen)
{
    char name[48];
    FormatEx(name, sizeof(name), "%s[%d]", field, link);
    GetEntPropString(watcher, Prop_Data, name, value, maxlen);
}

// The payload watcher of a stage, by its first checkpoint; -1 on other maps.
// A payload race has two in each stage (Pipeline, Nightfall): the attacking
// side's comes first, as it is BLU's cart whose stages were won.
int FindAotStageWatcher(int stage)
{
    int found = -1;
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (!IsAotStageWatcher(watcher, stage))
        {
            continue;
        }
        if (GetEntProp(watcher, Prop_Data, "m_iTeamNum") == GetAotAttackSide())
        {
            return watcher;
        }
        if (found == -1)
        {
            found = watcher;
        }
    }
    return found;
}

// The watcher's first checkpoint is one of the stage's points.
bool IsAotStageWatcher(int watcher, int stage)
{
    char name[64];
    GetAotWatcherLink(watcher, "m_iszLinkedCPs", 0, name, sizeof(name));
    return IsAotStagePoint(stage, name);
}

int FindAotWatcherCart(int watcher)
{
    char train[64];
    GetEntPropString(watcher, Prop_Data, "m_iszTrain", train, sizeof(train));
    return train[0] != '\0' ? FindAotEntityByName(train, "func_tracktrain") : -1;
}

// ---- On the tick ------------------------------------------------------------------------

void TickAotStageReplay()
{
    float now = GetGameTime();
    while (g_AotReplay.Length > 0 && view_as<float>(g_AotReplay.Get(0, 0)) <= now)
    {
        int entity = EntRefToEntIndex(g_AotReplay.Get(0, 2));
        int output = g_AotReplay.Get(0, 1);
        g_AotReplay.Erase(0);
        if (entity != INVALID_ENT_REFERENCE)
        {
            int watcher = FindAotStageWatcher(g_AotStage);
            int cart = watcher != -1 ? FindAotWatcherCart(watcher) : -1;
            FireEntityOutput(entity, g_AotReplayOutputs[output], cart != -1 && output == 0 ? cart : entity);
        }
    }
    if (g_AotStagePointsDue)
    {
        g_AotStagePointsDue = false;
        ResetAotControlPoints("stage");
    }
    if (g_AotReplayCartAt > 0.0 && now >= g_AotReplayCartAt)
    {
        g_AotReplayCartAt = 0.0;
        PlaceAotStageCart();
    }
    if (g_AotStageHoldUntil <= 0.0 || g_AotReplayCartAt > 0.0)
    {
        return;
    }
    HoldAotStage();
    if (now >= g_AotStageHoldUntil)
    {
        g_AotStageHoldUntil = 0.0;
        ReportAotStageReady();
    }
}

// Every cart of this stage (two in a payload race) on its track. The first
// node's own outputs fire here: the cart does not roll over it.
void PlaceAotStageCart()
{
    int placed = 0;
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (IsAotStageWatcher(watcher, g_AotStage) && PlaceAotWatcherCart(watcher))
        {
            placed++;
        }
    }
    if (placed == 0)
    {
        return;
    }
    HoldAotStage();
    // The Tank's route was planned as the round started, on the watcher of
    // that moment.
    ReplanAotTankRoute();
}

bool PlaceAotWatcherCart(int watcher)
{
    int cart = FindAotWatcherCart(watcher);
    if (cart == -1)
    {
        return false;
    }
    char node[64];
    GetEntPropString(watcher, Prop_Data, "m_iszStartNode", node, sizeof(node));
    int track = node[0] != '\0' ? FindAotEntityByName(node, "path_track") : -1;
    if (track == -1)
    {
        LogError("AOT: stage %d of %s has no start for its cart (%s)", g_AotStage + 1, g_AotMap, node);
        return false;
    }
    AcceptEntityInput(cart, "Stop");
    FireEntityOutput(track, "OnPass", cart);
    SetVariantString(node);
    AcceptEntityInput(cart, "TeleportToPathTrack");
    AotTrace("aot_stage_cart", "stage=%d node=%s team=%d", g_AotStage + 1, node, GetEntProp(watcher, Prop_Data, "m_iTeamNum"));
    return true;
}

// Only this stage's watchers are on, and the cart's capture area is on and
// takes this stage's first point, until BLU has it. Safe to repeat.
void HoldAotStage()
{
    int wanted = FindAotStageWatcher(g_AotStage);
    if (wanted == -1)
    {
        return;
    }
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        bool disabled = GetEntProp(watcher, Prop_Data, "m_bDisabled") != 0;
        if (disabled == IsAotStageWatcher(watcher, g_AotStage))
        {
            AcceptEntityInput(watcher, disabled ? "Enable" : "Disable");
        }
    }
    if (g_AotTankCartParts != null && g_AotTankCartParts.Length > 0)
    {
        // A Tank is out: the cart is hidden and takes no point.
        return;
    }
    char first[64];
    char current[64];
    GetAotWatcherLink(wanted, "m_iszLinkedCPs", 0, first, sizeof(first));
    int point = first[0] != '\0' ? FindAotEntityByName(first, "team_control_point") : -1;
    int area = FindEntityByClassname(-1, "trigger_capture_area");
    if (point == -1 || area == -1 || FindEntityByClassname(area, "trigger_capture_area") != -1 || GetEntProp(point, Prop_Send, "m_iTeamNum") == GetAotAttackSide())
    {
        return;
    }
    if (GetEntProp(area, Prop_Data, "m_bDisabled"))
    {
        AcceptEntityInput(area, "Enable");
    }
    GetEntPropString(area, Prop_Data, "m_iszCapPointName", current, sizeof(current));
    if (!StrEqual(current, first, false))
    {
        SetVariantString(first);
        AcceptEntityInput(area, "SetControlPoint");
    }
}

void ReportAotStageReady()
{
    float origin[3];
    int watcher = FindAotStageWatcher(g_AotStage);
    int cart = watcher != -1 ? FindAotWatcherCart(watcher) : -1;
    if (cart != -1)
    {
        GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", origin);
    }
    AotTrace("aot_stage_ready", "stage=%d cart=%d x=%.0f y=%.0f z=%.0f", g_AotStage + 1, cart != -1, origin[0], origin[1], origin[2]);
}

// ---- The wave -----------------------------------------------------------------------------

// A wave on a later stage begins: the earlier points are BLU's (map_rules.inc
// sets them in the same event, and again here a tick later), and what those
// points' own outputs switch is put right.
void HoldAotStageForWave()
{
    g_AotStagePointsDue = true;
    float until = GetGameTime() + AOT_REPLAY_WAVE_HOLD;
    if (g_AotStageHoldUntil < until)
    {
        g_AotStageHoldUntil = until;
    }
}

// The timer's setup ends in a second (attack_timer.inc).
void OpenAotStageGates(int timer)
{
    for (int stage = 0; stage < g_AotStage; stage++)
    {
        QueueAotReplay(GetGameTime() + AOT_REPLAY_GATES_DELAY + AOT_REPLAY_GATES_STEP * stage, 3, timer);
    }
}
