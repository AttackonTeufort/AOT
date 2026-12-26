// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_BARRIER_INCLUDED
    #endinput
#endif
#define _AOT_BLU_BARRIER_INCLUDED

// AOT: what a held BLU human sees where its spawn has no gate of its own.
// Between waves blu_gates.inc puts a human back who walks out of such a spawn;
// with nothing to see there it felt like an invisible wall (#104). AOT learns
// each exit the first time somebody is put back at it, and draws blue beams
// across it for every held human near it until the wave starts.
// Included from aot.sp, after blu_gates.inc.

#define AOT_BARRIER_SPRITE "materials/sprites/laserbeam.vmt"
#define AOT_BARRIERS 16
// Exits nearer than this to each other are one.
#define AOT_BARRIER_APART 96.0
#define AOT_BARRIER_SEEN 800.0
#define AOT_BARRIER_HALF_WIDTH 64.0
#define AOT_BARRIER_BEAMS 5
#define AOT_BARRIER_RISE 24.0
// Drawn this often, and each beam lives a little longer.
#define AOT_BARRIER_EVERY 1.0
#define AOT_BARRIER_LIFE 1.2

int g_AotBarrierSprite;
int g_AotBarriers;
// The middle of the exit at the feet, and the way along it (flat, unit length).
float g_AotBarrierAt[AOT_BARRIERS][3];
float g_AotBarrierAlong[AOT_BARRIERS][3];
float g_NextAotBarrierAt;

void StartAotBluBarrier()
{
    g_AotBarrierSprite = PrecacheModel(AOT_BARRIER_SPRITE, true);
    g_AotBarriers = 0;
}

// A human was put back from outside to inside.
void AddAotBluBarrier(const float inside[3], const float outside[3])
{
    for (int index = 0; index < g_AotBarriers; index++)
    {
        if (GetVectorDistance(g_AotBarrierAt[index], inside) < AOT_BARRIER_APART)
        {
            return;
        }
    }
    float along[3];
    along[0] = inside[1] - outside[1];
    along[1] = outside[0] - inside[0];
    if (g_AotBarriers == AOT_BARRIERS || NormalizeVector(along, along) < 0.1)
    {
        return;
    }
    g_AotBarrierAt[g_AotBarriers] = inside;
    g_AotBarrierAlong[g_AotBarriers] = along;
    g_AotBarriers++;
    AotTrace("aot_blu_barrier", "x=%.0f y=%.0f z=%.0f exits=%d", inside[0], inside[1], inside[2], g_AotBarriers);
    g_NextAotBarrierAt = 0.0;
}

void TickAotBluBarrier()
{
    if (g_AotBarriers == 0 || g_AotBarrierSprite == 0 || !IsAotBluSpawnHeld() || !AotDue(g_NextAotBarrierAt, AOT_BARRIER_EVERY))
    {
        return;
    }
    float at[3];
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!g_AotBluHeld[client] || !IsAotBluHuman(client) || IsFakeClient(client))
        {
            continue;
        }
        GetClientAbsOrigin(client, at);
        for (int index = 0; index < g_AotBarriers; index++)
        {
            if (GetVectorDistance(g_AotBarrierAt[index], at) < AOT_BARRIER_SEEN)
            {
                DrawAotBluBarrier(client, index);
            }
        }
    }
}

void DrawAotBluBarrier(int client, int index)
{
    static const int color[4] = { 90, 150, 255, 200 };
    float left[3];
    float right[3];
    for (int axis = 0; axis < 3; axis++)
    {
        left[axis] = g_AotBarrierAt[index][axis] - g_AotBarrierAlong[index][axis] * AOT_BARRIER_HALF_WIDTH;
        right[axis] = g_AotBarrierAt[index][axis] + g_AotBarrierAlong[index][axis] * AOT_BARRIER_HALF_WIDTH;
    }
    for (int beam = 0; beam < AOT_BARRIER_BEAMS; beam++)
    {
        left[2] = g_AotBarrierAt[index][2] + 8.0 + beam * AOT_BARRIER_RISE;
        right[2] = left[2];
        TE_SetupBeamPoints(left, right, g_AotBarrierSprite, 0, 0, 0, AOT_BARRIER_LIFE, 3.0, 3.0, 0, 0.0, color, 0);
        TE_SendToClient(client);
    }
}
