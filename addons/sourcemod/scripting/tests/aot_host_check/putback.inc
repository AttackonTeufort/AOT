// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_PUTBACK_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_PUTBACK_INCLUDED

// The AOT host check: a payload map put back between waves (aot/putback.inc),
// with the humans on RED.
//  1. When wave 1 begins, every door, spawn room and point is noted.
//  2. When wave 2 begins they are compared, each by the map's own number.
//  3. In wave 2 the robots are alone with the cart again, up to
//     PUTBACK_OBJECTIVE seconds, until they take a point and its doors open.
// One line a map:
//   [HOSTCHECK] PUTBACK map=<map> how=<put_back|restart|skipped|none>
//               rounds=<rounds started between the waves> at_win=<cart units
//               from its start when the wave was won> after=<the same when
//               wave 2 began> doors=<not as before> rooms=<...> points=<...>
//               captured=<wave 1>/<wave 2> gates=<...>/<...> cart=<...>/<...>
// Included from payload.inc.

#define PUTBACK_OBJECTIVE 180
#define PUTBACK_MAX 256
// The cart this far along in wave 2 is enough: a lost wave would follow.
#define PUTBACK_FAR 0.7

static const char g_PutbackKinds[][] = {"func_door", "func_respawnroom", "team_control_point"};

int g_PutbackId[3][PUTBACK_MAX];
int g_PutbackState[3][PUTBACK_MAX];
int g_PutbackDiffs[3];
int g_PutbackRounds;
char g_PutbackHow[16];
// 0 not in wave 2 yet, 1 the robots are on the cart, 2 done.
int g_PutbackStep;
int g_PutbackTicks;
int g_PutbackCaptured;
int g_PutbackGates;
float g_PutbackCart;
float g_PutbackAfter;
bool g_PutbackHooked;

void ResetPutback()
{
    if (!g_PutbackHooked)
    {
        g_PutbackHooked = true;
        HookEvent("teamplay_round_start", Event_PutbackRound, EventHookMode_PostNoCopy);
    }
    g_PutbackStep = 0;
    g_PutbackTicks = 0;
    g_PutbackRounds = 0;
    g_PutbackAfter = -1.0;
    strcopy(g_PutbackHow, sizeof(g_PutbackHow), "none");
}

public void Event_PutbackRound(Event event, const char[] name, bool dontBroadcast)
{
    if (g_WaveWon && g_PutbackStep == 0)
    {
        g_PutbackRounds++;
    }
}

// aot_cart_reset: what AOT did after the won wave, the last word counts.
void PutbackSawTrace(const char[] detail)
{
    int at = StrContains(detail, "result=");
    if (at != -1 && g_PutbackStep == 0)
    {
        SplitString(detail[at + 7], " ", g_PutbackHow, sizeof(g_PutbackHow));
        if (StrContains(detail[at + 7], " ") == -1)
        {
            strcopy(g_PutbackHow, sizeof(g_PutbackHow), detail[at + 7]);
        }
    }
}

int PutbackStateOf(int kind, int entity)
{
    if (kind == 0)
    {
        // Open or opening (TS_AT_TOP, TS_GOING_UP), or not. One that is open
        // for a moment only (doors.inc) counts as shut.
        int toggle = GetEntProp(entity, Prop_Data, "m_toggle_state");
        return (toggle == 0 || toggle == 2) && !IsDoorPassing(entity) ? 1 : 0;
    }
    return GetEntProp(entity, Prop_Send, "m_iTeamNum");
}

// compare: print and count what is not as it was noted.
void NotePutback(bool compare)
{
    for (int kind = 0; kind < 3; kind++)
    {
        int count = 0;
        int entity = -1;
        g_PutbackDiffs[kind] = 0;
        while (count < PUTBACK_MAX && (entity = FindEntityByClassname(entity, g_PutbackKinds[kind])) != -1)
        {
            int id = GetEntProp(entity, Prop_Data, "m_iHammerID");
            if (id == 0)
            {
                continue;
            }
            int now = PutbackStateOf(kind, entity);
            if (!compare)
            {
                g_PutbackId[kind][count] = id;
                g_PutbackState[kind][count++] = now;
                continue;
            }
            for (int i = 0; i < PUTBACK_MAX && g_PutbackId[kind][i] != 0; i++)
            {
                if (g_PutbackId[kind][i] == id && g_PutbackState[kind][i] != now)
                {
                    g_PutbackDiffs[kind]++;
                    PrintToServer("[HOSTCHECK] PUTBACK-DIFF kind=%s id=%d was=%d now=%d", g_PutbackKinds[kind], id, g_PutbackState[kind][i], now);
                    PrintGate(entity);
                }
            }
        }
        if (!compare && count < PUTBACK_MAX)
        {
            g_PutbackId[kind][count] = 0;
        }
    }
}

// Wave 2 began: compared, and the counts of wave 1 (play.inc) start again.
void PutbackSawWave2()
{
    if (!g_CartKnown || IsAttackMode() || g_PutbackStep != 0)
    {
        return;
    }
    g_PutbackAfter = PayloadCartFromStart();
    NotePutback(true);
    g_PutbackStep = 1;
    g_PutbackTicks = 0;
    g_PutbackCaptured = g_Captured;
    g_PutbackGates = g_Gates;
    g_PutbackCart = g_CartFar;
    g_Captured = 0;
    g_Gates = 0;
    g_CartFar = 0.0;
    g_LastCapture = -1000.0;
    NotePlayTrains();
    SnapshotDoors();
}

// Each second once wave 1 was won; true while the robots are on the cart.
bool PutbackTick()
{
    if (g_PutbackStep != 1)
    {
        return false;
    }
    g_PutbackTicks++;
    bool settled = g_Captured > 0 && GetGameTime() - g_LastCapture > PLAY_GATE;
    if (!settled && g_PutbackTicks < PUTBACK_OBJECTIVE && PutbackCartProgress() < PUTBACK_FAR && GameRules_GetRoundState() == RoundState_RoundRunning)
    {
        return true;
    }
    g_PutbackStep = 2;
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[HOSTCHECK] PUTBACK map=%s how=%s rounds=%d at_win=%.0f after=%.0f doors=%d rooms=%d points=%d captured=%d/%d gates=%d/%d cart=%.0f/%.0f",
        map, g_PutbackHow, g_PutbackRounds, g_CartAtWin, g_PutbackAfter, g_PutbackDiffs[0], g_PutbackDiffs[1], g_PutbackDiffs[2],
        g_PutbackCaptured, g_Captured, g_PutbackGates, g_Gates, g_PutbackCart, g_CartFar);
    g_Captured = g_PutbackCaptured;
    g_Gates = g_PutbackGates;
    g_CartFar = g_PutbackCart;
    return false;
}

float PutbackCartProgress()
{
    float best;
    int watcher = -1;
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        float progress = GetEntPropFloat(watcher, Prop_Send, "m_flTotalProgress");
        if (!GetEntProp(watcher, Prop_Data, "m_bDisabled") && progress > best)
        {
            best = progress;
        }
    }
    return best;
}
