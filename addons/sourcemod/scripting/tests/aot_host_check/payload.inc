// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_PAYLOAD_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_PAYLOAD_INCLUDED

// The AOT host check on a payload map, in the play of wave 1 (play.inc):
//   - forward spawns: robots that spawn after the robots took a checkpoint
//     spawn in BLU's next room, not in the first one (payload_spawns.inc).
//     Where each robot life starts is kept; lives that start PAYLOAD_SETTLE
//     seconds or more after the first capture are later lives, and a later
//     life that starts within PAYLOAD_HOME units of a first life's start
//     started in the first room;
//   - the cart reset: after the won wave the cart is back at its start
//     (payload_reset.inc), measured once wave 2 is being readied.
// One line a map, when the map has a cart:
//   [HOSTCHECK] CART map=<map> captured=<n> first=<first lives> later=<later
//               lives> home=<later lives in the first room> forward_moves=<AOT's
//               forward-spawn moves> at_win=<cart units from its start when
//               the wave was won> after=<units from its start between waves>
//               resets=<AOT's cart resets> reset=<0|1>
// Included from aot_host_check.sp after play.inc.

#define PAYLOAD_MAX_LIVES 128
#define PAYLOAD_SETTLE 8.0
#define PAYLOAD_HOME 400.0
// A cart this close to its start is back.
#define PAYLOAD_BACK 64.0
// The distance of a cart that is not on the map any more.
#define PAYLOAD_NO_CART 99999.0

float g_FirstLives[PAYLOAD_MAX_LIVES][3];
int g_FirstCount;
int g_LaterCount;
int g_LaterHome;
float g_FirstCaptureAt;
int g_ForwardMoves;
int g_CartResets;
float g_CartAtWin;
float g_CartAfter;
// The carts' numbers in the map and where they start.
int g_CartId[PLAY_MAX_TRAINS];
float g_CartStart[PLAY_MAX_TRAINS][3];
bool g_CartKnown;

#include "doors.inc"
#include "putback.inc"
#include "won.inc"

void ResetPayload()
{
    g_FirstCount = 0;
    g_LaterCount = 0;
    g_LaterHome = 0;
    g_FirstCaptureAt = -1.0;
    g_ForwardMoves = 0;
    g_CartResets = 0;
    g_CartAtWin = -1.0;
    g_CartAfter = -1.0;
    g_CartKnown = false;
    ResetPutback();
    ResetWon();
}

// From PlayWaveBegan, after NotePlayTrains: where the carts start.
void PayloadWaveBegan()
{
    g_CartKnown = false;
    for (int i = 0; i < PLAY_MAX_TRAINS; i++)
    {
        int train = EntRefToEntIndex(g_Trains[i]);
        g_CartId[i] = train != INVALID_ENT_REFERENCE ? GetEntProp(train, Prop_Data, "m_iHammerID") : 0;
        if (train != INVALID_ENT_REFERENCE)
        {
            g_CartKnown = true;
            g_CartStart[i] = g_TrainStart[i];
        }
    }
    // Compared on every map (won.inc), not only where a cart ran.
    NotePutback(false);
}

// How far the farthest cart is from its start now. A round restart makes the
// carts again, so they are looked up by their number each time.
float PayloadCartFromStart()
{
    float farthest;
    for (int i = 0; i < PLAY_MAX_TRAINS && g_CartId[i] != 0; i++)
    {
        int train = -1;
        while ((train = FindEntityByClassname(train, "func_tracktrain*")) != -1 && GetEntProp(train, Prop_Data, "m_iHammerID") != g_CartId[i])
        {
        }
        float distance = PAYLOAD_NO_CART;
        if (train != -1)
        {
            float now[3];
            GetEntPropVector(train, Prop_Data, "m_vecAbsOrigin", now);
            distance = GetVectorDistance(now, g_CartStart[i]);
        }
        farthest = distance > farthest ? distance : farthest;
    }
    return farthest;
}

void PayloadCaptured()
{
    if (g_FirstCaptureAt < 0.0)
    {
        g_FirstCaptureAt = GetGameTime();
    }
}

void PayloadWaveWon()
{
    if (g_CartKnown)
    {
        g_CartAtWin = PayloadCartFromStart();
    }
}

// Between waves, every second until wave 2 begins.
void PayloadBetweenWaves()
{
    if (g_CartKnown)
    {
        g_CartAfter = PayloadCartFromStart();
    }
}

void PayloadSawTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "aot_forward_spawns"))
    {
        g_ForwardMoves++;
    }
    else if (StrEqual(kind, "aot_cart_reset"))
    {
        g_CartResets++;
        PutbackSawTrace(detail);
    }
    WonSawTrace(kind, detail);
}

// A robot life began in wave 1: where it stands one frame later.
void PayloadSawSpawn(int client)
{
    if (g_CartKnown)
    {
        RequestFrame(Frame_PayloadSpawn, GetClientUserId(client));
    }
}

void Frame_PayloadSpawn(int userid)
{
    int client = GetClientOfUserId(userid);
    if (client <= 0 || !IsClientInGame(client) || !IsPlayerAlive(client))
    {
        return;
    }
    float at[3];
    GetClientAbsOrigin(client, at);
    if (g_FirstCaptureAt < 0.0)
    {
        if (g_FirstCount < PAYLOAD_MAX_LIVES)
        {
            for (int axis = 0; axis < 3; axis++)
            {
                g_FirstLives[g_FirstCount][axis] = at[axis];
            }
            g_FirstCount++;
        }
        return;
    }
    if (GetGameTime() - g_FirstCaptureAt < PAYLOAD_SETTLE)
    {
        return;
    }
    g_LaterCount++;
    for (int i = 0; i < g_FirstCount; i++)
    {
        if (GetVectorDistance(at, g_FirstLives[i]) <= PAYLOAD_HOME)
        {
            g_LaterHome++;
            return;
        }
    }
}

void PrintPayload(const char[] map, int captured)
{
    if (!g_CartKnown)
    {
        return;
    }
    bool reset = g_CartAtWin < PAYLOAD_BACK || (g_CartAfter >= 0.0 && g_CartAfter < PAYLOAD_BACK);
    PrintToServer("[HOSTCHECK] CART map=%s captured=%d first=%d later=%d home=%d forward_moves=%d at_win=%.0f after=%.0f resets=%d reset=%d",
        map, captured, g_FirstCount, g_LaterCount, g_LaterHome, g_ForwardMoves, g_CartAtWin, g_CartAfter, g_CartResets, reset);
}
