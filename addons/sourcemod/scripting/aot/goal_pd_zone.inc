// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_GOAL_PD_ZONE_INCLUDED
    #endinput
#endif
#define _AOT_GOAL_PD_ZONE_INCLUDED

// Player Destruction (#71), the capture zones: how a carrier banks its points.
//   - TF2 banks in the zone's own think (CCaptureZone::PlayerDestructionThink),
//     which a zone only gets when it activates while the game type is Player
//     Destruction. With Mann vs. Machine on the type is MvM, so no zone had it
//     and nobody could bank. AOT activates each zone once more with the type
//     set to Player Destruction for that one call; from then on TF2 banks as
//     on any pd_ map: the zone's delay between points, both teams blocking each
//     other, the score outputs, the HUD.
//   - TF2's robot with a flag walks to the first zone of its own team, open or
//     not (CTFBot::GetFlagCaptureZone). So with the robots attacking one zone
//     at a time is theirs: an open one, else the one they wait at. The others
//     belong to the defenders. With humans attacking the teams stay the map's.
//   - Some zones score nothing (pd_watergate's two base zones have no score
//     output; a point banked there is gone). They are never the robots' zone.
//   - In Mann vs. Machine a robot that touches a zone with a flag plants the
//     bomb (CTFBotMvMDeployBomb): it says so to everybody and blows itself up.
//     A robot with a pickup does not feel the zone; the zone still feels it.
//   - A zone no robot can walk to is brought to them (goal_pd_way.inc).
//   - A robot with a pickup is no bomb carrier either: its three upgrades
//     (taunt, warning sound, buffs) are put off for the length of the map.
// All of it only with aot_pd_rd_scoring 1; at 0 goal_pd_zone_old.inc runs.
// Included from aot.sp, before goal_pd.inc.

#define AOT_PD_MAX_ZONES 8
// TF_GAMETYPE_PD in the SDK's ETFGameType.
#define AOT_PD_GAME_TYPE 8
// Seconds to a carrier's upgrade that never comes.
#define AOT_PD_NO_UPGRADE 100000.0

// The map's zones as entity references, the team each had from the map, and
// whether it scores.
int g_AotPdZones[AOT_PD_MAX_ZONES] = {INVALID_ENT_REFERENCE, ...};
int g_AotPdZoneTeam[AOT_PD_MAX_ZONES];
bool g_AotPdZoneScores[AOT_PD_MAX_ZONES];
// The slot of the zone the robots bank at, or -1.
int g_AotPdZoneWanted = -1;
// The hammer ids of the zones with a score output; read once per map.
ArrayList g_AotPdScoringIds;
// Robots whose touch is hooked, by user id.
int g_AotPdRobotHook[MAXPLAYERS + 1];
bool g_AotPdUpgradesOff;
float g_AotPdUpgradeWas[AOT_CARRIER_MAX_LEVEL];
// aot_pd_rd_scoring as this map started with it, and whether it was read.
bool g_AotPdScoring;
bool g_AotPdScoringRead;

// The setting holds for the whole map: the two ways to bank do not mix.
bool UseAotPdScoring()
{
    if (!g_AotPdScoringRead)
    {
        g_AotPdScoringRead = true;
        g_AotPdScoring = g_CvarAotPdRdScoring.BoolValue;
    }
    return g_AotPdScoring;
}

// ---- The zones of the map -------------------------------------------------------

int GetAotPdZone(int slot)
{
    int zone = EntRefToEntIndex(g_AotPdZones[slot]);
    return zone == INVALID_ENT_REFERENCE ? -1 : zone;
}

// The zone is on, scores, and is this team's or nobody's.
bool IsAotPdZoneOpen(int slot, int team)
{
    int zone = GetAotPdZone(slot);
    return zone != -1 && IsAotPdZoneOf(slot, team) && !GetEntProp(zone, Prop_Data, "m_bDisabled");
}

bool IsAotPdZoneOf(int slot, int team)
{
    return g_AotPdZoneScores[slot] && (g_AotPdZoneTeam[slot] == 0 || g_AotPdZoneTeam[slot] == team);
}

// Which zones of the map file have an output that scores.
void ReadAotPdScoringZones()
{
    g_AotPdScoringIds = new ArrayList();
    char key[64];
    char value[256];
    for (int index = 0; index < EntityLump.Length(); index++)
    {
        EntityLumpEntry entry = EntityLump.Get(index);
        if (entry.GetNextKey("classname", value, sizeof(value)) != -1 && StrEqual(value, "func_capturezone", false))
        {
            bool scores;
            int id;
            for (int pair = 0; pair < entry.Length; pair++)
            {
                entry.Get(pair, key, sizeof(key), value, sizeof(value));
                if (StrEqual(key, "OnCapTeam1_PD", false) || StrEqual(key, "OnCapTeam2_PD", false))
                {
                    scores = true;
                }
                else if (StrEqual(key, "hammerid", false))
                {
                    id = StringToInt(value);
                }
            }
            if (scores)
            {
                g_AotPdScoringIds.Push(id);
            }
        }
        delete entry;
    }
}

// A zone scores when the map says so; with nothing to tell them apart, all do.
bool DoesAotPdZoneScore(int zone)
{
    if (g_AotPdScoringIds == null)
    {
        ReadAotPdScoringZones();
    }
    return g_AotPdScoringIds.Length == 0 || g_AotPdScoringIds.FindValue(GetEntProp(zone, Prop_Data, "m_iHammerID")) != -1;
}

// The slot of this zone; a new zone gets one. -1 when there is no room.
int NoteAotPdZone(int zone)
{
    int ref = AotEntRef(zone);
    int slot = -1;
    for (int index = 0; index < AOT_PD_MAX_ZONES; index++)
    {
        if (g_AotPdZones[index] == ref)
        {
            return index;
        }
        if (slot == -1 && GetAotPdZone(index) == -1)
        {
            slot = index;
        }
    }
    if (slot == -1)
    {
        return -1;
    }
    g_AotPdZones[slot] = ref;
    g_AotPdZoneTeam[slot] = GetEntProp(zone, Prop_Send, "m_iTeamNum");
    g_AotPdZoneScores[slot] = DoesAotPdZoneScore(zone);
    if (g_AotPdZoneWanted == slot)
    {
        g_AotPdZoneWanted = -1;
    }
    StartAotPdZone(zone);
    AotTrace("aot_pd_zone", "zone=%d slot=%d team=%d scores=%d open=%d", zone, slot, g_AotPdZoneTeam[slot], g_AotPdZoneScores[slot],
        !GetEntProp(zone, Prop_Data, "m_bDisabled"));
    return slot;
}

// The zone activates as on a Player Destruction map, which starts its banking.
void StartAotPdZone(int zone)
{
    int type = GameRules_GetProp("m_nGameType");
    GameRules_SetProp("m_nGameType", AOT_PD_GAME_TYPE);
    ActivateEntity(zone);
    GameRules_SetProp("m_nGameType", type);
}

// ---- The robots' zone -----------------------------------------------------------

// How near a zone is to a carrier of the team, else to a robot; -1 with none.
float GetAotPdZoneGap(int slot, int team, float center[3])
{
    GetAotEntityCenter(GetAotPdZone(slot), center);
    float gap = GetAotPdCarrierGap(team, center);
    return gap >= 0.0 ? gap : GetAotPdRobotGap(center, true);
}

// The nearest zone the team can bank at, or -1. Open ones only, or closed ones
// as well.
int FindAotPdZoneSlot(int team, bool open)
{
    int best = -1;
    float bestGap = -1.0;
    float center[3];
    for (int slot = 0; slot < AOT_PD_MAX_ZONES; slot++)
    {
        if (GetAotPdZone(slot) == -1 || !IsAotPdZoneOf(slot, team) || (open && !IsAotPdZoneOpen(slot, team)))
        {
            continue;
        }
        float gap = GetAotPdZoneGap(slot, team, center);
        if (best == -1 || (gap >= 0.0 && (bestGap < 0.0 || gap < bestGap)))
        {
            best = slot;
            bestGap = gap;
        }
    }
    return best;
}

// The open zone the team banks at, with its place on the floor, or -1.
int FindAotPdOpenZone(int team, float origin[3])
{
    int slot = g_AotPdZoneWanted;
    if (slot == -1 || !IsAotPdZoneOpen(slot, team))
    {
        slot = FindAotPdZoneSlot(team, true);
    }
    if (slot == -1)
    {
        return -1;
    }
    int zone = GetAotPdZone(slot);
    GetAotPdZonePlace(zone, origin);
    return zone;
}

int CountAotPdOpenZones(int team)
{
    int open;
    for (int slot = 0; slot < AOT_PD_MAX_ZONES; slot++)
    {
        open += IsAotPdZoneOpen(slot, team) ? 1 : 0;
    }
    return open;
}

// Every zone banks, and the robots own the one they go to.
void KeepAotPdZones()
{
    int zone = -1;
    while ((zone = FindEntityByClassname(zone, "func_capturezone")) != -1)
    {
        NoteAotPdZone(zone);
    }
    HookAotPdBank();
    if (IsAotBluAttack())
    {
        ResetAotPdWays();
        return;
    }
    int side = GetAotAttackSide();
    // They keep to an open zone until it closes.
    if (g_AotPdZoneWanted == -1 || !IsAotPdZoneOpen(g_AotPdZoneWanted, side))
    {
        int slot = FindAotPdZoneSlot(side, true);
        if (slot == -1 && (g_AotPdZoneWanted == -1 || GetAotPdZone(g_AotPdZoneWanted) == -1))
        {
            slot = FindAotPdZoneSlot(side, false);
        }
        if (slot != -1 && slot != g_AotPdZoneWanted)
        {
            g_AotPdZoneWanted = slot;
            AotTrace("aot_pd_zone_wanted", "zone=%d slot=%d open=%d", GetAotPdZone(slot), slot, IsAotPdZoneOpen(slot, side));
        }
    }
    for (int slot = 0; slot < AOT_PD_MAX_ZONES; slot++)
    {
        zone = GetAotPdZone(slot);
        int team = slot == g_AotPdZoneWanted ? side : GetAotDefendTeam();
        if (zone != -1 && GetEntProp(zone, Prop_Send, "m_iTeamNum") != team)
        {
            SetEntProp(zone, Prop_Send, "m_iTeamNum", team);
        }
    }
    zone = g_AotPdZoneWanted == -1 ? -1 : GetAotPdZone(g_AotPdZoneWanted);
    if (zone != -1)
    {
        KeepAotPdZoneInReach(zone, side);
    }
}

// ---- The robots that carry ---------------------------------------------------------

// Every robot's touch is hooked once, and carriers get no bomb upgrades.
void KeepAotPdRobots()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsFakeClient(client) && g_AotPdRobotHook[client] != GetClientUserId(client))
        {
            g_AotPdRobotHook[client] = GetClientUserId(client);
            SDKHook(client, SDKHook_Touch, OnAotPdRobotTouch);
        }
    }
    if (g_AotPdUpgradesOff)
    {
        return;
    }
    g_AotPdUpgradesOff = true;
    for (int level = 0; level < AOT_CARRIER_MAX_LEVEL; level++)
    {
        ConVar cvar = g_CvarAotCarrierInterval[level];
        if (cvar != null)
        {
            g_AotPdUpgradeWas[level] = cvar.FloatValue;
            cvar.FloatValue = AOT_PD_NO_UPGRADE;
        }
    }
}

// The robot's side of the touch: with a pickup it plants no bomb in a zone.
public Action OnAotPdRobotTouch(int robot, int other)
{
    if (other <= MaxClients || GetAotMapMode() != AOT_MAPMODE_PD || GetAotPdCarried(robot) == -1)
    {
        return Plugin_Continue;
    }
    char classname[32];
    GetEntityClassname(other, classname, sizeof(classname));
    return StrEqual(classname, "func_capturezone") ? Plugin_Handled : Plugin_Continue;
}

// Map end or plugin end: the upgrades and the zones' teams as they were.
void ResetAotPdZones()
{
    if (g_AotPdUpgradesOff)
    {
        g_AotPdUpgradesOff = false;
        for (int level = 0; level < AOT_CARRIER_MAX_LEVEL; level++)
        {
            if (g_CvarAotCarrierInterval[level] != null)
            {
                g_CvarAotCarrierInterval[level].FloatValue = g_AotPdUpgradeWas[level];
            }
        }
    }
    ResetAotPdWays();
    g_AotPdZoneWanted = -1;
    delete g_AotPdScoringIds;
    for (int slot = 0; slot < AOT_PD_MAX_ZONES; slot++)
    {
        int zone = GetAotPdZone(slot);
        if (zone != -1)
        {
            SetEntProp(zone, Prop_Send, "m_iTeamNum", g_AotPdZoneTeam[slot]);
        }
        g_AotPdZones[slot] = INVALID_ENT_REFERENCE;
    }
    for (int client = 1; client <= MaxClients; client++)
    {
        g_AotPdRobotHook[client] = 0;
    }
}
