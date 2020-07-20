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

#if defined _respawn_include_cap_area
  #endinput
#endif
#define _respawn_include_cap_area

/**
 * Returns the index of a trigger_capture_area's associated team_control_point.
 *
 * @param cap_area         Index of the trigger_capture_area.
 * @return                 Index of the trigger_capture_area's team_control_point.
 */
stock CapArea_GetControlPoint(cap_area) {

  decl String:control_point_name[64];
  GetEntPropString(cap_area, Prop_Data, "m_iszCapPointName", control_point_name, sizeof(control_point_name));
  return Entity_FindByName(control_point_name, "team_control_point");

}

/*
 * Set the capture time of a trigger_capture_area and reflect changes on the HUD.
 * A netural control point caps twice as slowly as an owned control point.
 *
 * @param cap_area        Index of the trigger_capture_area.
 * @param owner           Assume this to be the owner of the point.
 * @noreturn
 */
stock CapArea_SetCaptureTime(cap_area, TFTeam:owner = TFTeam:-1) {

  // Find the team_control_point associated with this trigger_capture_area.
  new cap_point = CapArea_GetControlPoint(cap_area);

  // Which control point is this? (can be 0-7)
  new point_index = GetEntProp(cap_point, Prop_Data, "m_iPointIndex");

  // Get the base capture time.
  new Float:cap_time = GetConVarFloat(cvar_cap_time);

  // Calculate point capture time based on the number of points and captures that have taken place.
  cap_time = cap_time * float(Game_CountCapPoints()) * (1.0 + (float(roundstat_caps[0] + roundstat_caps[1]) / 2.0));

  // Set point capture time.
  Entity_SetKeyValueFloat(cap_area, "area_time_to_cap", cap_time);

  // Disable team capture multipliers.
  Entity_SetKeyValue(cap_area, "team_numcap_2", 1);
  Entity_SetKeyValue(cap_area, "team_numcap_3", 1);

  // Reflect the new capture time on clients' HUDs.
  SetEntPropFloat(objective, Prop_Data, "m_flTeamCapTime", cap_time * 2, _:TFTeam_Red  * 8 + point_index);
  SetEntPropFloat(objective, Prop_Data, "m_flTeamCapTime", cap_time * 2, _:TFTeam_Blue * 8 + point_index);

}

/**
 * Returns the entity index of the capture area associated with a point index.
 *
 * @param point_index     Point index (0-7).
 * @return                Entity index of a trigger_capture_area, or -1 if none found.
 */
stock CapArea_FindByIndex(point_index) {

  new cap_area = -1;
  new cap_point = -1;
  while ((cap_area = FindEntityByClassname(cap_area, "trigger_capture_area")) != -1) {
    cap_point = CapArea_GetControlPoint(cap_area);
    if (CapPoint_GetIndex(cap_point) == point_index) {
      return cap_area;
    }
  }
  return -1;

}

/**
 * Gets or creates a name for the given trigger_capture_area.
 *
 * @param cap_area        Entity index of a trigger_capture_area.
 * @param name            Reference to a string to pass the name into.
 * @param len             Length of the given string.
 */
stock CapArea_GetName(cap_area, String:name[], len) {

  Entity_GetName(cap_area, name, len);
  if (StrEqual(name, "")) {
    Format(name, len, "cap_area_%d", CapPoint_GetIndex(CapArea_GetControlPoint(cap_area)));
    Entity_SetName(cap_area, name);
  }

}

/**
 * Locks a capture area.
 *
 * @param cap_area        Entity index of a trigger_capture_area.
 */
stock CapArea_Lock(cap_area) {

  SetVariantString("2 0");
  AcceptEntityInput(cap_area, "SetTeamCanCap");
  SetVariantString("3 0");
  AcceptEntityInput(cap_area, "SetTeamCanCap");

}

/**
 * Unlocks a capture area.
 *
 * @param cap_area        Entity index of a trigger_capture_area.
 */
stock CapArea_Unlock(cap_area) {

  SetVariantString("2 1");
  AcceptEntityInput(cap_area, "SetTeamCanCap");
  SetVariantString("3 1");
  AcceptEntityInput(cap_area, "SetTeamCanCap");

}

/**
 * Sets the owner of a capture area and its associated control point.
 *
 * @param cap_area        Entity index of a trigger_capture_area.
 * @param team            TFTeam that should own this point.
 */
stock CapArea_SetOwner(cap_area, TFTeam:team) {

  new cap_point = CapArea_GetControlPoint(cap_area);

  // Perform the reown.
  CapPoint_SetOwner(cap_point, team);

  // Update ownership variable if this is a single-point map.
  if (num_cap_points == 1) cap_owner = team;

  // Force this capture area to recalculate its capture status by tricking it into thinking it has a new point.
  decl String:control_point_name[64];
  GetEntPropString(cap_area, Prop_Data, "m_iszCapPointName", control_point_name, sizeof(control_point_name));
  SetVariantString(control_point_name);
  AcceptEntityInput(cap_area, "SetControlPoint");

  // Manually reset the point name.
  SetEntPropString(cap_area, Prop_Data, "m_iszCapPointName", control_point_name);

}
