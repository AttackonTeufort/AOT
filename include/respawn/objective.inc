/**
 * Copyright © 2014-2016 awk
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

#if defined _respawn_include_objective
  #endinput
#endif
#define _respawn_include_objective

/**
 * Returns index of the team owning a Control Point.
 *
 * @param point            Point index.
 * @return                 The team that owns the control point.
 */
stock TFTeam:Objective_GetPointOwner(point) {

  return TFTeam:GetEntProp(objective, Prop_Data, "m_iOwner", 4, point);

}

/**
 * Returns true if Control Point has cap time on it.
 *
 * @param point            Point index.
 * @return                 True if point has cap time.
 */
stock Objective_PointHasCapTime(point) {

  return (GetEntProp(objective, Prop_Data, "m_iCappingTeam", 4, point) > 0);

}
