/**
 * Copyright © 2014-2017 awk
 *
 * This file is part of ARENA: RESPAWN.
 *
 * ARENA: RESPAWN is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published
 * by the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * ARENA: RESPAWN is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with ARENA: RESPAWN.  If not, see <http://www.gnu.org/licenses/>.
 */

#if defined _respawn_include_game
  #endinput
#endif
#define _respawn_include_game

/**
 * Returns the number of in-game players.
 *
 * @return                 Number of players on RED and BLU.
 */
stock Game_CountActivePlayers() {
  new n = 0;
  for (new i = 1; i <= MaxClients; i++) {
    if (IsValidClient(i) && (GetClientTeam(i) == _:TFTeam_Red || GetClientTeam(i) == _:TFTeam_Blue)) {
      n++;
    }
  }
  return n;
}

/**
 * Restocks the health and ammo of all players.
 *
 * @noreturn
 */
stock Game_RegeneratePlayers() {

  for (new i = 1; i <= MaxClients; i++) {

    if (IsValidClient(i) && (GetClientTeam(i) == _:TFTeam_Red || GetClientTeam(i) == _:TFTeam_Blue)) {
      TF2_RegeneratePlayer(i);
    }

  }

}

/**
 * Returns the number of control points in the map.
 *
 * @return                 The number of team_control_point entities present.
 */
stock Game_CountCapPoints() {

  return num_cap_points;

}

/**
 * Returns the number of entities of the given class present in the game.
 *
 * @param classname        The classname to search for.
 * @param include_marked   Whether to include entities marked for death.
 * @return                 The number of the given entity type present.
 */
stock Game_CountEntities(const String:classname[], bool:include_marked = true) {

  new count = 0;
  new ent = -1;
  while ((ent = FindEntityByClassname(ent, classname)) != -1) {
    if (include_marked || !(Entity_GetEFlags(ent) & EFL_KILLME)) {
      count++;
    }
  }
  return count;

}

/**
 * Returns the amount of time (in seconds) since a control point was last captured.
 *
 * @return                 Time since a control point was last captured.
 */
stock Game_TimeSinceLastCap() {

  return GetGameTime() - last_cap_time;

}

/**
 * Replaces entities of a given classname with new entities in the same
 * position and rotation with the replacement classname.
 *
 * @param old_classname    Classname to search for.
 * @param new_classname    Classname to replace with.
 * @noreturn
 */
stock Game_ReplaceEntities(const String:old_classname[], const String:new_classname[]) {

  new ent = -1;
  while ((ent = FindEntityByClassname(ent, old_classname)) != -1) {
    Entity_ReplaceWith(ent, new_classname);
  }

}

/**
 * Finds the position of the average spawn location of the given team.
 *
 * @param team             Team index.
 * @param pos              Vector of the average spawn location.
 * @noreturn
 */
stock Game_AveragePlayerSpawn(team, Float:pos[3]) {

  new spawn = -1;
  new spawn_team = 0;
  new count = 0;
  new Float:avg_pos[3] = { 0.0, ... };
  decl Float:spawn_pos[3];
  while ((spawn = FindEntityByClassname(spawn, "info_player_teamspawn")) != -1) {
    spawn_team = GetEntProp(spawn, Prop_Data, "m_iInitialTeamNum");
    if (team == 0) {
      if (spawn_team < 2 || spawn_team > 3) continue;
    } else {
      if (spawn_team != team) continue;
    }
    Entity_GetTrueAbsOrigin(spawn, spawn_pos);
    avg_pos[0] += spawn_pos[0];
    avg_pos[1] += spawn_pos[1];
    avg_pos[2] += spawn_pos[2];
    count++;
  }

  if (count > 0) {
    pos[0] = avg_pos[0] / count;
    pos[1] = avg_pos[1] / count;
    pos[2] = avg_pos[2] / count;
  } else {
    pos[0] = 0.0;
    pos[1] = 0.0;
    pos[2] = 0.0;
  }

}

/**
 * Returns the number of players in the Arena queue, if any exist.
 *
 * @return                 Number of players in the queue.
 */
stock Game_PlayersInQueue() {

  new count;
  for (new i = 1; i <= MaxClients; i++) {
    if (IsValidClient(i) && Player_InArenaQueue(i)) {
      count++;
    }
  }
  return count;

}

/**
 * Resets all consumable items in play.
 *
 * @noreturn
 */
stock Game_ResetConsumables() {

  // Remove dropped Sandviches from the world. (Heavy is sad.)
  new healthpack = -1;
  decl String:model_name[32];
  while ((healthpack = FindEntityByClassname(healthpack, "item_healthkit_medium")) != -1) {

    if (IsValidEntity(healthpack)) {
      GetEntPropString(healthpack, Prop_Data, "m_ModelName", model_name, sizeof(model_name));
      if (StrContains(model_name, "plate") > -1) {
        AcceptEntityInput(healthpack, "Kill");
      }
    }

  }

  // Undo any consumable effects (Bonk, Crit-a-Cola, etc.)
  for (new i = 1; i <= MaxClients; i++) {
    if (!IsValidClient(i)) continue;
    for (new j = 0; j < sizeof(consumable_conds); j++) {
      if (TF2_IsPlayerInCondition(i, consumable_conds[j])) {
        TF2_RemoveCondition(i, consumable_conds[j]);
      }
    }
  }

}

/*
 * Resets all Uber meters to 0.
 *
 * @noreturn
 */
stock Game_ResetUberMeters() {

  new weapon = -1;
  for (new i = 1; i <= MaxClients; i++) {

    if (IsValidClient(i) && TF2_GetPlayerClass(i) == TFClass_Medic) {
      weapon = GetPlayerWeaponSlot(i, 1);
      if (IsValidEntity(weapon)) {
        SetEntPropFloat(GetPlayerWeaponSlot(i, 1), Prop_Send, "m_flChargeLevel", 0.0);
      }
    }

  }

}

/*
 * Finds the center of the map, defined as the origin of the map's central
 * control point.
 *
 * @noreturn
 */
stock Game_MapCenter(float pos[3]) {

  // Fall back to averaging spawn rooms if this is an odd configuration.
  if (Game_CountCapPoints() % 2 == 0) {
    Game_AveragePlayerSpawn(view_as<int>(TFTeam_Unassigned), pos);
    return;
  }

  // Otherwise, find the central cap point.
  int point = CapPoint_FindByIndex(RoundToFloor(Game_CountCapPoints() / 2.0));
  Entity_GetTrueAbsOrigin(point, pos);
  return;

}

/*
 * Helper method to get the X coordinate of the map center.
 *
 * @return                The value of the X coordinate.
 */
float Game_MapCenterX() {

  float pos[3];
  Game_MapCenter(pos);
  return pos[0];

}

/*
 * Helper method to get the Y coordinate of the map center.
 *
 * @return                The value of the Y coordinate.
 */
float Game_MapCenterY() {

  float pos[3];
  Game_MapCenter(pos);
  return pos[1];

}
