// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// Whether the Tank stops a player who walks into it. Included from
// aot_tank_hit_test.sp.

// A standing player's box, sent at the Tank from all around it and put in its
// middle: the Tank has to stop the first ones and to hold the last one. The gap
// is from its middle to the player's.
void PlayersAt(int tank)
{
    static const float mins[3] = { -24.0, -24.0, 0.0 };
    static const float maxs[3] = { 24.0, 24.0, 82.0 };
    float middle[3];
    float angles[3];
    float from[3];
    float end[3];
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", middle);
    GetEntPropVector(tank, Prop_Data, "m_angAbsRotation", angles);
    middle[2] += 8.0;
    char gaps[96];
    int through;
    for (int way = 0; way < 8; way++)
    {
        float turn = DegToRad(angles[1] + 45.0 * way);
        from = middle;
        from[0] += Cosine(turn) * 250.0;
        from[1] += Sine(turn) * 250.0;
        TR_ClipRayHullToEntity(from, middle, mins, maxs, MASK_PLAYERSOLID, tank);
        TR_GetEndPosition(end);
        bool hit = TR_DidHit() && !TR_StartSolid();
        through += hit ? 0 : 1;
        Format(gaps, sizeof(gaps), "%s %.0f", gaps, hit ? GetVectorDistance(end, middle) : -1.0);
    }
    TR_ClipRayHullToEntity(middle, middle, mins, maxs, MASK_PLAYERSOLID, tank);
    bool inside = TR_StartSolid() || TR_DidHit();
    through += inside ? 0 : 1;
    g_PlayersThrough += through;
    PrintToServer("[TANKHIT] PLAYERS size=%.2f stop=%d through=%d inside=%d gaps=%s", g_Tanks[g_Size], g_Stop + 1, through, inside, gaps);
}
