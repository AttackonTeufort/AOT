// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_SPAWN_STATION_INCLUDED
    #endinput
#endif
#define _AOT_SPAWN_STATION_INCLUDED

// AOT: upgrades on a map with no resupply cabinet near the humans' spawn.
// AOT's upgrade stations are the map's cabinets (map_load.inc). The arena,
// Versus Saxton Hale and Zombie Infection maps have none, so nobody could
// spend a credit there. On such a map the place where a human side spawns is
// the station: one func_upgradestation around each group of its spawn points
// (what BLU's spawn room is on an mvm_ map, blu_upgrades.inc).
// A round restart removes them; the shared tick puts them back.
// Included from aot.sp, after blu_upgrades.inc.

// A cabinet nearer than this to any spawn point of the side is its station.
#define AOT_STATION_NEAR 1500.0
// Each station is a box this far around a spawn point, and covers the others in it.
#define AOT_STATION_REACH 160.0
#define AOT_STATION_HEIGHT 96.0
#define AOT_STATION_LIMIT 16
// A trigger needs a model; TF2 always has this one, and nobody sees it.
#define AOT_STATION_MODEL "models/error.mdl"
#define AOT_SOLID_BBOX 2

float g_NextAotStationAt;

// Every two seconds from the shared tick.
void TickAotSpawnStations()
{
    if (!AotDue(g_NextAotStationAt, 2.0) || !AreAotMapRulesWanted())
    {
        return;
    }
    // A reversed map has its humans on BLU only (map_swap.inc).
    if (!g_AotMapSwapped)
    {
        MakeAotSpawnStations(TFTeam_Red, AOT_RED_UPGRADES_NAME);
    }
    if (AotCvarAllowsBluHumans())
    {
        MakeAotSpawnStations(TFTeam_Blue, AOT_BLU_UPGRADES_NAME);
    }
}

void MakeAotSpawnStations(TFTeam team, const char[] name)
{
    ArrayList spots = new ArrayList(3);
    float spot[3];
    float other[3];
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (!IsAotTeamSpawnInUse(entity, team))
        {
            continue;
        }
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", spot);
        if (IsAotStationNear(spot))
        {
            delete spots;
            return;
        }
        bool covered = spots.Length >= AOT_STATION_LIMIT;
        for (int index = 0; index < spots.Length && !covered; index++)
        {
            spots.GetArray(index, other, 3);
            covered = FloatAbs(other[0] - spot[0]) < AOT_STATION_REACH && FloatAbs(other[1] - spot[1]) < AOT_STATION_REACH && FloatAbs(other[2] - spot[2]) < AOT_STATION_HEIGHT * 0.5;
        }
        if (!covered)
        {
            spots.PushArray(spot, 3);
        }
    }
    int made;
    for (int index = 0; index < spots.Length; index++)
    {
        spots.GetArray(index, spot, 3);
        made += MakeAotSpawnStation(spot, name) ? 1 : 0;
    }
    if (spots.Length > 0)
    {
        AotTrace("aot_spawn_station", "team=%d places=%d made=%d", team, spots.Length, made);
    }
    delete spots;
}

bool IsAotStationNear(const float spot[3])
{
    float origin[3];
    float mins[3];
    float maxs[3];
    int station = -1;
    while ((station = FindEntityByClassname(station, "func_upgradestation")) != -1)
    {
        // A brush of the map may have its place in its bounds, not in its origin.
        GetEntPropVector(station, Prop_Data, "m_vecAbsOrigin", origin);
        GetEntPropVector(station, Prop_Send, "m_vecMins", mins);
        GetEntPropVector(station, Prop_Send, "m_vecMaxs", maxs);
        for (int axis = 0; axis < 3; axis++)
        {
            origin[axis] += (mins[axis] + maxs[axis]) * 0.5;
        }
        if (GetVectorDistance(origin, spot) < AOT_STATION_NEAR)
        {
            return true;
        }
    }
    return false;
}

bool MakeAotSpawnStation(const float spot[3], const char[] name)
{
    int station = CreateEntityByName("func_upgradestation");
    if (station == -1)
    {
        return false;
    }
    PrecacheModel(AOT_STATION_MODEL);
    DispatchKeyValue(station, "targetname", name);
    DispatchKeyValue(station, "start_disabled", "0");
    DispatchKeyValue(station, "model", AOT_STATION_MODEL);
    DispatchKeyValueVector(station, "origin", spot);
    if (!DispatchSpawn(station))
    {
        AcceptEntityInput(station, "Kill");
        return false;
    }
    ActivateEntity(station);
    float mins[3] = {-AOT_STATION_REACH, -AOT_STATION_REACH, -16.0};
    float maxs[3] = {AOT_STATION_REACH, AOT_STATION_REACH, AOT_STATION_HEIGHT};
    SetEntProp(station, Prop_Send, "m_nSolidType", AOT_SOLID_BBOX);
    SetEntPropVector(station, Prop_Send, "m_vecMins", mins);
    SetEntPropVector(station, Prop_Send, "m_vecMaxs", maxs);
    SetEntProp(station, Prop_Send, "m_fEffects", GetEntProp(station, Prop_Send, "m_fEffects") | AOT_EF_NODRAW);
    // TF2 takes the new size when the entity moves.
    TeleportEntity(station, spot, NULL_VECTOR, NULL_VECTOR);
    return true;
}
