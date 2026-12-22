// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_CP_GATE_INCLUDED
    #endinput
#endif
#define _AOT_CP_GATE_INCLUDED

// AOT: the gate on the humans' next control point (cp_rules.inc). It shuts at
// each wave start and after each point the humans take; it opens once they
// destroyed the share of the wave's robots it asks for since it shut. Off by
// default (aot_cp_gate_share_max 0): it then asks for no robots, shuts no
// point and says nothing.
// While it is shut, every point the humans could take now is shut for their
// team: the capture area's SetTeamCanCap "<team> 0", which stops a capture on
// every point (also on a point that needs only itself, which TF2 lets a team
// take while locked: cp_dustbowl's first point of each stage, cp_gravelpit's A
// and B). Where the robots own the point, SetLocked 1 too: TF2's lock on the
// HUD. A point the robots own and lock has no robots counted on it while the
// lock lasts (TF2's TeamMayCapturePoint), which does not matter: nobody can
// take it then. AOT gives back only what it changed. The robots still go for
// a shut point (robot_goal.inc reads AOT's own lock as open).
// Included from cp_rules.inc.

// The robots to destroy for the gate to open; 0 while it is open, -1 when it
// shut and the share is not worked out yet (at the next tick, once TF2 counted
// the wave's robots).
int g_AotCpNeed;
// Robots destroyed since the gate last shut, and in this wave.
int g_AotCpKills;
int g_AotCpWaveKills;
char g_AotCpWhy[16];
bool g_AotCpTold;
// The capture areas AOT shut, the point index of each and the team shut out.
int g_AotCpHeldArea[AOT_CP_MAX_AREAS] = {INVALID_ENT_REFERENCE, ...};
int g_AotCpHeldAreaIndex[AOT_CP_MAX_AREAS];
int g_AotCpHeldAreaTeam[AOT_CP_MAX_AREAS];
// The points AOT shuts by index, the team shut out, and the ones it locked.
bool g_AotCpHeld[AOT_MAX_POINTS];
int g_AotCpHeldTeam;
int g_AotCpLockedPoint[AOT_MAX_POINTS] = {INVALID_ENT_REFERENCE, ...};

// AOT's gate shuts this point for this team now.
bool IsAotCpHeld(int index, int team)
{
    return index >= 0 && index < AOT_MAX_POINTS && g_AotCpHeld[index] && g_AotCpHeldTeam == team;
}

// AOT locked this point (the gate's HUD lock), not the map.
bool IsAotCpLockedByAot(int index)
{
    return index >= 0 && index < AOT_MAX_POINTS && EntRefToEntIndex(g_AotCpLockedPoint[index]) != INVALID_ENT_REFERENCE;
}

void ShutAotCpGate(const char[] why)
{
    g_AotCpNeed = -1;
    g_AotCpKills = 0;
    g_AotCpTold = false;
    strcopy(g_AotCpWhy, sizeof(g_AotCpWhy), why);
}

// The share of the wave's robots the gate asks for in this wave.
float GetAotCpGateShare()
{
    int wave = GetAotWave();
    float share = g_CvarAotCpGateShare.FloatValue + g_CvarAotCpGateWave.FloatValue * float(wave > 1 ? wave - 1 : 0);
    float most = g_CvarAotCpGateMax.FloatValue;
    return share > most ? most : share;
}

// The robots the wave sends in all (TF2's count on the wave's HUD).
int GetAotCpWaveRobots(int resource)
{
    if (!HasEntProp(resource, Prop_Send, "m_nMannVsMachineWaveEnemyCount"))
    {
        return 0;
    }
    return GetEntProp(resource, Prop_Send, "m_nMannVsMachineWaveEnemyCount");
}

// Robots of the wave not destroyed yet: the wave's count less the ones
// destroyed (support robots count as destroyed too), and never fewer than
// the ones alive now.
int CountAotCpRobotsLeft(int resource)
{
    int alive;
    for (int client = 1; client <= MaxClients; client++)
    {
        alive += IsAotRobot(client) ? 1 : 0;
    }
    int left = GetAotCpWaveRobots(resource) - g_AotCpWaveKills;
    return left > alive ? left : alive;
}

void WorkOutAotCpGate(int resource)
{
    float share = GetAotCpGateShare();
    int total = GetAotCpWaveRobots(resource);
    int need = RoundToCeil(share * float(total));
    int left = CountAotCpRobotsLeft(resource);
    if (need > left)
    {
        need = left;
    }
    AotTrace("cp_gate", "state=shut need=%d share=%.3f total=%d left=%d wave=%d why=%s", need, share, total, left, GetAotWave(), g_AotCpWhy);
    if (need <= 0)
    {
        g_AotCpNeed = 0;
        AotTrace("cp_gate", "state=open kills=0 why=nothing_to_destroy");
        return;
    }
    g_AotCpNeed = need;
    LogMessage("AOT: on %s the humans' next control point is shut until they destroy %d robots (%.0f%% of the wave's %d, wave %d, after the %s)",
        g_AotMap, need, share * 100.0, total, GetAotWave(), StrEqual(g_AotCpWhy, "capture") ? "point they took" : "wave start");
}

void OpenAotCpGate()
{
    LogMessage("AOT: on %s the humans' next control point is open: they destroyed %d robots", g_AotMap, g_AotCpKills);
    AotTrace("cp_gate", "state=open kills=%d need=%d", g_AotCpKills, g_AotCpNeed);
    if (g_AotCpTold)
    {
        PrintToChatAll("\x04[AOT]\x01 The next control point is unlocked. Capture it before the robots take it back!");
    }
    g_AotCpNeed = 0;
    g_AotCpTold = false;
    ReleaseAotCpGate();
}

// Robots still to destroy before the gate opens; 0 when it is open.
int GetAotCpGateLeft()
{
    if (g_AotCpNeed <= 0)
    {
        return 0;
    }
    return g_AotCpNeed > g_AotCpKills ? g_AotCpNeed - g_AotCpKills : 0;
}

// Every AOT_CP_TICK in a wave on a control point map (cp_rules.inc).
void TickAotCpGate(int resource)
{
    if (g_AotCpNeed == -1)
    {
        WorkOutAotCpGate(resource);
    }
    if (g_AotCpNeed > 0 && GetAotCpGateShare() <= 0.0)
    {
        // Turned off in a wave: the points it shut open below, with no message.
        g_AotCpNeed = 0;
        g_AotCpTold = false;
        AotTrace("cp_gate", "state=open kills=%d why=turned_off", g_AotCpKills);
    }
    if (g_AotCpNeed > 0)
    {
        // Fewer robots left than the gate asks for: it asks for those.
        int most = g_AotCpKills + CountAotCpRobotsLeft(resource);
        if (most < g_AotCpNeed)
        {
            g_AotCpNeed = most;
        }
        if (g_AotCpKills >= g_AotCpNeed)
        {
            OpenAotCpGate();
        }
    }
    int count = GetAotCpPointCount(resource);
    int held;
    for (int index = 0; index < count; index++)
    {
        bool want = g_AotCpNeed > 0 && CanAotHumansTakePoint(resource, index);
        if (want)
        {
            // Again each tick: the map's own logic may open it.
            HoldAotCpPoint(resource, index);
            held++;
        }
        else if (g_AotCpHeld[index])
        {
            ReleaseAotCpPoint(index);
        }
    }
    if (held > 0 && !g_AotCpTold)
    {
        g_AotCpTold = true;
        PrintToChatAll("\x04[AOT]\x01 The next control point is locked. Destroy %d more robots to unlock it.", GetAotCpGateLeft());
    }
}

void HoldAotCpPoint(int resource, int index)
{
    int humans = GetAotTargetTeam();
    int point = FindAotCpPoint(index);
    if (point == -1)
    {
        return;
    }
    bool first = !g_AotCpHeld[index];
    g_AotCpHeld[index] = true;
    g_AotCpHeldTeam = humans;
    int shut;
    if (GetAotPointArray(resource, "m_bTeamCanCap", index + humans * AOT_MAX_POINTS))
    {
        char input[8];
        FormatEx(input, sizeof(input), "%d 0", humans);
        int area = -1;
        while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
        {
            if (GetAotCpAreaIndex(area) == index && RememberAotCpArea(area, index, humans))
            {
                SetVariantString(input);
                AcceptEntityInput(area, "SetTeamCanCap");
                shut++;
            }
        }
    }
    bool locked;
    if (GetAotPointArray(resource, "m_iOwner", index) == GetAotRobotTeam() && !GetAotPointArray(resource, "m_bCPLocked", index))
    {
        SetVariantInt(1);
        AcceptEntityInput(point, "SetLocked");
        g_AotCpLockedPoint[index] = AotEntRef(point);
        locked = true;
    }
    if (first || shut > 0 || locked)
    {
        AotTrace("cp_hold", "index=%d team=%d areas=%d hud_lock=%d again=%d left=%d", index, humans, shut, IsAotCpLockedByAot(index), !first, GetAotCpGateLeft());
    }
}

// False when every slot is taken (the area stays as the map has it).
bool RememberAotCpArea(int area, int index, int team)
{
    int ref = AotEntRef(area);
    int free = -1;
    for (int slot = 0; slot < AOT_CP_MAX_AREAS; slot++)
    {
        if (g_AotCpHeldArea[slot] == ref)
        {
            g_AotCpHeldAreaTeam[slot] = team;
            return true;
        }
        if (free == -1 && EntRefToEntIndex(g_AotCpHeldArea[slot]) == INVALID_ENT_REFERENCE)
        {
            free = slot;
        }
    }
    if (free == -1)
    {
        return false;
    }
    g_AotCpHeldArea[free] = ref;
    g_AotCpHeldAreaIndex[free] = index;
    g_AotCpHeldAreaTeam[free] = team;
    return true;
}

// The point as the map has it again: the areas AOT shut open for that team
// (not the ones map_rules.inc keeps shut: the defenders never take the
// attackers' first points), and AOT's lock off.
void ReleaseAotCpPoint(int index)
{
    char input[8];
    int opened;
    for (int slot = 0; slot < AOT_CP_MAX_AREAS; slot++)
    {
        int area = EntRefToEntIndex(g_AotCpHeldArea[slot]);
        if (g_AotCpHeldArea[slot] == INVALID_ENT_REFERENCE || g_AotCpHeldAreaIndex[slot] != index)
        {
            continue;
        }
        g_AotCpHeldArea[slot] = INVALID_ENT_REFERENCE;
        if (area == INVALID_ENT_REFERENCE || IsAotCpKeptShut(area, g_AotCpHeldAreaTeam[slot]))
        {
            continue;
        }
        FormatEx(input, sizeof(input), "%d 1", g_AotCpHeldAreaTeam[slot]);
        SetVariantString(input);
        AcceptEntityInput(area, "SetTeamCanCap");
        opened++;
    }
    int point = EntRefToEntIndex(g_AotCpLockedPoint[index]);
    g_AotCpLockedPoint[index] = INVALID_ENT_REFERENCE;
    if (point != INVALID_ENT_REFERENCE)
    {
        SetVariantInt(0);
        AcceptEntityInput(point, "SetLocked");
    }
    if (g_AotCpHeld[index])
    {
        AotTrace("cp_release", "index=%d areas=%d hud_lock=%d", index, opened, point != INVALID_ENT_REFERENCE);
    }
    g_AotCpHeld[index] = false;
}

// map_rules.inc shuts the defending team out of the points the attacking
// team owns at the start; those stay shut.
bool IsAotCpKeptShut(int area, int team)
{
    if (!AreAotMapRulesWanted() || team != GetAotDefendTeam())
    {
        return false;
    }
    char name[64];
    FindAotAreaPoint(area, name, sizeof(name));
    int point = name[0] != '\0' ? FindAotEntityByName(name, "team_control_point") : -1;
    return point != -1 && GetEntProp(point, Prop_Data, "m_iDefaultOwner") == GetAotAttackSide();
}

void ReleaseAotCpGate()
{
    for (int index = 0; index < AOT_MAX_POINTS; index++)
    {
        if (g_AotCpHeld[index] || g_AotCpLockedPoint[index] != INVALID_ENT_REFERENCE)
        {
            ReleaseAotCpPoint(index);
        }
    }
}

// A new map: nothing AOT changed is left.
void ForgetAotCpGate()
{
    g_AotCpNeed = 0;
    g_AotCpKills = 0;
    g_AotCpWaveKills = 0;
    g_AotCpTold = false;
    for (int slot = 0; slot < AOT_CP_MAX_AREAS; slot++)
    {
        g_AotCpHeldArea[slot] = INVALID_ENT_REFERENCE;
    }
    for (int index = 0; index < AOT_MAX_POINTS; index++)
    {
        g_AotCpHeld[index] = false;
        g_AotCpLockedPoint[index] = INVALID_ENT_REFERENCE;
    }
}
