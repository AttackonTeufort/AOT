// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_UPGRADES_INCLUDED
    #endinput
#endif
#define _AOT_BLU_UPGRADES_INCLUDED

// AOT: where a BLU human buys upgrades. TF2's upgrade station has no team
// rule: any player touching a func_upgradestation is in the upgrade zone
// (CUpgrades::UpgradeTouch), and a purchase only needs the zone and the
// money (the "MVM_Upgrade" command, CUpgrades::PlayerPurchasingUpgrade).
// Purchases, refunds and the checkpoint a lost wave restores are kept per
// player, not per team (CPopulationManager's upgrade history).
//   - AOT maps: while the map loads, BLU's resupply cabinets get a station
//     as RED's do (map_load.inc), when the mode lets humans on BLU.
//   - mvm_ maps have no station on BLU's side, and neither has an AOT map
//     that loaded in defend mode: there, BLU's spawn room is the upgrade
//     zone for BLU humans (m_bInUpgradeZone, what a station sets).
// The money comes from blu_cash.inc.
// Included from aot.sp.

// AOT set the upgrade zone for this human in BLU's spawn room.
bool g_AotSpawnUpgradeZone[MAXPLAYERS + 1];

// map_load.inc adds BLU's stations while the map loads, before the configs
// of the new map have run; the cvar holds the mode as last set.
bool AotCvarAllowsBluHumans()
{
    char value[16];
    g_CvarAotMode.GetString(value, sizeof(value));
    return ParseAotMode(value) != AOT_MODE_DEFEND;
}

bool AotMapHasBluUpgradeStation()
{
    return FindAotEntityByName(AOT_BLU_UPGRADES_NAME, "func_upgradestation") != -1;
}

// Called with the spawn room state (blu_spawn.inc).
void SetAotSpawnUpgradeZone(int client, bool inBluSpawn)
{
    bool zone = inBluSpawn && !AotMapHasBluUpgradeStation();
    if (zone == g_AotSpawnUpgradeZone[client])
    {
        return;
    }
    g_AotSpawnUpgradeZone[client] = zone;
    SetEntProp(client, Prop_Send, "m_bInUpgradeZone", zone);
    AotTrace("blu_upgrade_zone", "client=%d on=%d", client, zone);
}

// At a spawn or a disconnect; AOT sets the zone again once the human stands
// in the room.
void ResetAotSpawnUpgradeZone(int client)
{
    if (g_AotSpawnUpgradeZone[client] && IsAotClient(client))
    {
        SetEntProp(client, Prop_Send, "m_bInUpgradeZone", false);
    }
    g_AotSpawnUpgradeZone[client] = false;
}
