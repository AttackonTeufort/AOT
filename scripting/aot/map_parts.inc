// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_MAP_PARTS_INCLUDED
    #endinput
#endif
#define _AOT_MAP_PARTS_INCLUDED

// AOT: the parts of a mixed map. cppl_gavle's first stage has two control
// points and no cart, and its second has the cart. What the round being played
// is about comes from map_mode_round.inc (IsAotCartRound); this file says it
// ahead of time, for each wave of a mission, so a wave on control points sends
// no Tank (mission_tanks.inc). With the humans attacking, wave after wave plays
// stage after stage (attack_stages.inc). With the robots attacking, a round
// always starts at the first stage, so the map is its first part.
// Included from aot.sp after attack_stages.inc.

// The map's parts in order, as its last mission load found them: whether each
// has a cart. Fewer than two: the map is one part.
bool g_AotPartHasCart[AOT_MAX_STAGES];
int g_AotParts;

// A Tank may run here: the map's own carts make it payload or payload race
// (map_mode.inc decides, for every part of AOT), in a part the waves reach.
bool IsAotTankMap()
{
    if (!HasAotMapCart())
    {
        return false;
    }
    // With the robots attacking, every wave is the map's first part.
    return g_AotParts < 2 || IsAotBluAttack() || g_AotPartHasCart[0];
}

void ReadAotMapParts()
{
    g_AotParts = 0;
    if (!HasAotMapCart())
    {
        return;
    }
    // FindAotStages fills the stages being played: they stay as they are.
    int count = g_AotStageCount;
    int rounds[AOT_MAX_STAGES];
    rounds = g_AotStageRounds;
    FindAotStages();
    g_AotParts = g_AotStageCount;
    for (int stage = 0; stage < g_AotParts; stage++)
    {
        g_AotPartHasCart[stage] = !IsAotPointStage(stage);
    }
    g_AotStageCount = count;
    g_AotStageRounds = rounds;
}

// This wave of the mission is played where no Tank can run.
bool IsAotNoTankWave(int wave)
{
    if (!HasAotMapCart())
    {
        return true;
    }
    if (g_AotParts < 2 || wave < 1)
    {
        return false;
    }
    return !g_AotPartHasCart[IsAotBluAttack() ? (wave - 1) % g_AotParts : 0];
}

bool HasAotNoTankWaves()
{
    for (int wave = 1; wave <= AOT_MAX_STAGES; wave++)
    {
        if (IsAotNoTankWave(wave))
        {
            return true;
        }
    }
    return false;
}

// The stage has control points to stand on and no cart: a part of a mixed map
// (cppl_gavle's first).
bool IsAotPointStage(int stage)
{
    if (FindAotStageWatcher(stage) != -1)
    {
        return false;
    }
    int points;
    int point = -1;
    char name[64];
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
        if (!IsAotStagePoint(stage, name))
        {
            continue;
        }
        if (!IsAotStandingPoint(point))
        {
            return false;
        }
        points++;
    }
    return points > 0;
}
