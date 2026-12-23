// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// The parts of a mixed map (#103): on a map that has a cart, what each wave
// is played on, read from the map's own entities PARTS_AFTER seconds into
// the wave, next to what AOT put on the players' screen. cppl_gavle's first
// stage has two control points and no cart, and its second has the cart; with
// the humans attacking, wave 1 is the first and wave 2 the second.
//   [HOSTCHECK] PART map=<map> wave=<n> carts=<on> points=<of this round>
//               standing=<of those, taken by standing on them>
//               hud=<TF2's HUD type: 2 control points, 3 payload>
//               tanks=<Tanks out> ok=<0|1>
// Not ok: a cart that is on without the payload bar, or points to stand on
// and no cart with the payload bar or a Tank. aot_host_check.sp calls
// PartsSawWaveBegin() at each wave's start; tools/host-check-parts.ts reads it.

#define PARTS_AFTER 5.0
#define PARTS_HUD_CP 2
#define PARTS_HUD_ESCORT 3

void PartsSawWaveBegin()
{
    if (CountCartWatchers(false) > 0)
    {
        CreateTimer(PARTS_AFTER, Timer_Parts, _, TIMER_FLAG_NO_MAPCHANGE);
    }
}

// The watchers that follow a track; a watcher without one only makes
// something glow. on: only those the round follows.
int CountCartWatchers(bool on)
{
    int count;
    int watcher = -1;
    char node[64];
    while ((watcher = FindEntityByClassname(watcher, "team_train_watcher")) != -1)
    {
        if (on && GetEntProp(watcher, Prop_Data, "m_bDisabled"))
        {
            continue;
        }
        GetEntPropString(watcher, Prop_Data, "m_iszStartNode", node, sizeof(node));
        count += node[0] != '\0' ? 1 : 0;
    }
    return count;
}

// The point's capture area stands still: it does not ride a cart.
bool IsStandingPoint(int point)
{
    char name[64];
    char wanted[64];
    GetEntPropString(point, Prop_Data, "m_iName", name, sizeof(name));
    int area = -1;
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
    {
        GetEntPropString(area, Prop_Data, "m_iszCapPointName", wanted, sizeof(wanted));
        if (StrEqual(name, wanted))
        {
            return GetEntPropEnt(area, Prop_Data, "m_hMoveParent") == -1;
        }
    }
    return false;
}

public Action Timer_Parts(Handle timer)
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    if (resource == -1)
    {
        return Plugin_Stop;
    }
    bool rounds = GetEntProp(resource, Prop_Send, "m_bPlayingMiniRounds") != 0;
    int points;
    int standing;
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
        if (rounds && (index < 0 || !GetEntProp(resource, Prop_Send, "m_bInMiniRound", _, index)))
        {
            continue;
        }
        points++;
        standing += IsStandingPoint(point) ? 1 : 0;
    }
    int tanks;
    int tank = -1;
    while ((tank = FindEntityByClassname(tank, "tank_boss")) != -1)
    {
        tanks++;
    }
    int carts = CountCartWatchers(true);
    int hud = GameRules_GetProp("m_nHudType");
    bool onPoints = carts == 0 && points > 0 && standing == points;
    bool ok = carts > 0 ? hud == PARTS_HUD_ESCORT : (!onPoints || (hud == PARTS_HUD_CP && tanks == 0));
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    PrintToServer("[HOSTCHECK] PART map=%s wave=%d carts=%d points=%d standing=%d hud=%d tanks=%d ok=%d", map,
        GetEntProp(resource, Prop_Send, "m_nMannVsMachineWaveCount"), carts, points, standing, hud, tanks, ok);
    return Plugin_Stop;
}
