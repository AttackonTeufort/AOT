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

#if defined _respawn_include_spawnbase
  #endinput
#endif
#define _respawn_include_spawnbase

#define SPAWNBASE_MAX 16
#define SPAWNBASE_ZONE_SIZE 64.0
#define SPAWNBASE_DISP_SIZE 512.0

ArrayList spawnbases;

char map_pickups[][] = { "item_healthkit_small",
                         "item_healthkit_medium",
                         "item_healthkit_full",
                         "item_ammopack_small",
                         "item_ammopack_medium",
                         "item_ammopack_full" };

public void SpawnBase_OnPluginStart() {

  SpawnBase_Clear();

}

public void SpawnBase_Clear() {

  if (spawnbases != INVALID_HANDLE) { delete spawnbases; }
  spawnbases = CreateArray(SPAWNBASE_MAX, 0);

}

public void SpawnBase_Create(float[3] pos) {

  StringMap spawnbase;
  for (int i = 0; i < spawnbases.Length; i++) {
    spawnbase = spawnbases.Get(i);
    if (spawnbase != INVALID_HANDLE) {
      float other_pos[3];
      spawnbase.GetArray("origin", other_pos, sizeof(other_pos));
      if (pos[0] == other_pos[0] &&
          pos[1] == other_pos[1] &&
          pos[2] == other_pos[2]) {
        return; // Don't create a duplicate spawnbase.
      }
    }
  }

  spawnbase = CreateTrie();

  // Store this base's position.
  spawnbase.SetArray("origin", pos, sizeof(pos), false);

  // Create base prop.
  int base_prop = CreateEntityByName("prop_dynamic");
  DispatchKeyValueVector(base_prop, "origin", pos);
  DispatchKeyValue(base_prop, "model", MODEL_BASE);
  DispatchSpawn(base_prop);
  ActivateEntity(base_prop);
  spawnbase.SetValue("base_prop", base_prop);

  // Put our other stuff slightly above the prop.
  pos[2] += 4;

  // Create capture area.
  int zone = CreateEntityByName("func_capturezone");
  DispatchKeyValueVector(zone, "origin", pos);
  DispatchKeyValue(zone, "TeamNum", "0");
  DispatchSpawn(zone);
  ActivateEntity(zone);
  SetEntityModel(zone, MODEL_NULL);
  float min_bounds[3];
  min_bounds[0] = -SPAWNBASE_ZONE_SIZE/2;
  min_bounds[1] = -SPAWNBASE_ZONE_SIZE/2;
  min_bounds[2] = 0.0;
  float max_bounds[3];
  max_bounds[0] = SPAWNBASE_ZONE_SIZE/2;
  max_bounds[1] = SPAWNBASE_ZONE_SIZE/2;
  max_bounds[2] = SPAWNBASE_ZONE_SIZE*2;
  SetEntPropVector(zone, Prop_Send, "m_vecMins", min_bounds);
  SetEntPropVector(zone, Prop_Send, "m_vecMaxs", max_bounds);
  SetEntProp(zone, Prop_Send, "m_nSolidType", 2);
  int effects = GetEntProp(zone, Prop_Send, "m_fEffects");
  effects |= 32;
  SetEntProp(zone, Prop_Send, "m_fEffects", effects);
  spawnbase.SetValue("capturezone", zone);
  HookSingleEntityOutput(zone, "OnCapTeam1", SpawnBase_OnCapture);
  HookSingleEntityOutput(zone, "OnCapTeam2", SpawnBase_OnCapture);

  // Calculate the angle from here to the map center.
  float delta_x = Game_MapCenterX() - pos[0];
  float delta_y = Game_MapCenterY() - pos[1];
  float angle_rad = ArcTangent2(delta_y, delta_x);
  float angle_deg = angle_rad * (180.0 / PI);
  spawnbase.SetValue("angle", angle_deg);

  // Create spectator camera.
  int spectator_camera = -1;

  float spectator_target[3];
  spectator_target[0] = pos[0];
  spectator_target[1] = pos[1];
  spectator_target[2] = pos[2] + 4.0;

  float spectator_pos[3];

  float spec_angle_rad;
  float spec_angle_deg;

  float ground_angle;
  float min_dist;
  float max_dist;

  for (int settings = 0; settings < 2; settings++) {

    switch (settings) {
      case 0: {
        ground_angle = 20.0;
        min_dist = 128.0;
        max_dist = 256.0;
      }
      case 1: {
        ground_angle = 60.0;
        min_dist = 64.0;
        max_dist = 128.0;
      }
    }

    for (int attempt = 0; attempt < 3; attempt++) {

      switch (attempt) {
        case 0: {
          spec_angle_rad = angle_rad;
          spec_angle_deg = angle_deg;
        }
        case 1: {
          if (FloatAbs(delta_x) > FloatAbs(delta_y)) {
            spec_angle_rad = ArcTangent2(0.0, delta_x);
          } else {
            spec_angle_rad = ArcTangent2(delta_y, 0.0);
          }
          spec_angle_deg = spec_angle_rad * (180.0 / PI);
        }
        case 2: {
          if (FloatAbs(delta_x) > FloatAbs(delta_y)) {
            if (delta_y < 16.0) continue;
            spec_angle_rad = ArcTangent2(delta_y, 0.0);
          } else {
            if (delta_x < 16.0) continue;
            spec_angle_rad = ArcTangent2(0.0, delta_x);
          }
          spec_angle_deg = spec_angle_rad * (180.0 / PI);
         }
      }

      for (int dir = -1; dir <= 1; dir += 2) {

        spectator_pos[0] = spectator_target[0] + (Cosine (spec_angle_rad) * min_dist * dir);
        spectator_pos[1] = spectator_target[1] + (Sine   (spec_angle_rad) * min_dist * dir);
        spectator_pos[2] = spectator_target[2] + (Tangent(ground_angle * (PI / 180.0)) * min_dist);

        TR_TraceRay(
          spectator_target,
          spectator_pos,
          MASK_PLAYERSOLID,
          RayType_EndPoint
        );

        if (TR_DidHit()) continue; // Too small of a space to spectate in

        spectator_pos[0] = spectator_target[0] + (Cosine (spec_angle_rad) * max_dist * dir);
        spectator_pos[1] = spectator_target[1] + (Sine   (spec_angle_rad) * max_dist * dir);
        spectator_pos[2] = spectator_target[2] + (Tangent(ground_angle * (PI / 180.0)) * max_dist);

        TR_TraceRay(
          spectator_target,
          spectator_pos,
          MASK_PLAYERSOLID,
          RayType_EndPoint
        );

        if (TR_DidHit()) {
          TR_GetEndPosition(spectator_pos);
        }

        float spectator_angles[3];
        spectator_angles[0] = ground_angle;
        spectator_angles[1] = spec_angle_deg;
        spectator_angles[2] = 0.0;

        if (dir > 0) {
          spectator_angles[1] += 180.0;
          if (spectator_angles[1] > 360.0) { spectator_angles[1] -= 360.0; }
        }

        spectator_camera = CreateEntityByName("info_observer_point");
        DispatchKeyValueVector(spectator_camera, "origin", spectator_pos);
        DispatchKeyValueVector(spectator_camera, "angles", spectator_angles);
        DispatchKeyValue(spectator_camera, "defaultwelcome", "0");

        DispatchSpawn(spectator_camera);
        ActivateEntity(spectator_camera);

        break;

      }

      if (spectator_camera > -1) break;

    }

    if (spectator_camera > -1) break;

  }

  if (spectator_camera < 0) {
    Log("WARNING: Failed to create spectator camera for point at %.1f %.1f %.1f",
        pos[0], pos[1], pos[2]);
  } else {
    spawnbase.SetValue("observer", spectator_camera);
  }

  spawnbases.Push(spawnbase);

  // Return pos[] to normal
  pos[2] -= 4.0;

}

public void SpawnBase_OnCapture(char[] output, int caller, int activator, float delay) {

  StringMap base;
  int zone;
  for (int i = 0; i < spawnbases.Length; i++) {
    base = spawnbases.Get(i);
    base.GetValue("capturezone", zone);
    if (caller == zone) {
      TFTeam team;
      if (StrEqual(output, "OnCapTeam1")) {
        team = TFTeam_Red;
      } else if (StrEqual(output, "OnCapTeam2")) {
        team = TFTeam_Blue;
      } else {
        team = TFTeam_Unassigned;
      }
      if (SpawnBase_Owner(base) == team) {
        // Recapture - trigger a full team respawn!

        // Respawn effects.
        float origin[3];
        SpawnBase_Origin(base, origin);
        TeleportEntity(lightning, origin, NULL_VECTOR, NULL_VECTOR);
        AcceptEntityInput(lightning, "FireUser1");

        // Perform the respawn.
        Team_RespawnWithEffects(team);
        base.SetValue("base_last_cap_time", GetGameTime());

      } else if (SpawnBase_Owner(base) != TFTeam_Unassigned) {
        SpawnBase_Disable(base);
      }
      SpawnBase_Activate(base, team);
      roundstat_caps[view_as<int>(team) - 2] += 1;

      // If this map has no central cap point,
      // declare a victory if a team has captured every spawnpoint.
      if (Game_CountCapPoints() < 1 && SpawnBase_Count() > 1) {

        int num_owned;
        for (int j = 0; j < SpawnBase_Count(); j++) {
          if (SpawnBase_Owner(SpawnBase_FindByIndex(j)) == team) {
            num_owned++;
          }
        }

        if (num_owned >= SpawnBase_Count()) {
          // SMLIB's Game_EndRound is broken for anything but stalemates
          int game_round_win = CreateEntityByName("game_round_win");
          char team_str[4];
          IntToString(view_as<int>(team), team_str, sizeof(team_str));
          DispatchKeyValue(game_round_win, "TeamNum", team_str);
          DispatchKeyValue(game_round_win, "force_map_reset", "1");

          SetVariantInt(view_as<int>(team));
          AcceptEntityInput(game_round_win, "SetTeam");
          AcceptEntityInput(game_round_win, "RoundWin");
        }

      }

      return;
    }
  }

}

int SpawnBase_Count() {

  return spawnbases.Length;

}

bool SpawnBase_BasesEnabled() {

  return spawnbases.Length > 0;

}

void SpawnBase_Origin(StringMap base, float pos[3]) {

  base.GetArray("origin", pos, sizeof(pos));

}

float SpawnBase_Angle(StringMap base) {

  float angle;
  base.GetValue("angle", angle);
  return angle;

}

TFTeam SpawnBase_Owner(StringMap base) {

  int owner;
  if (base.GetValue("team", owner)) {
    return view_as<TFTeam>(owner);
  } else {
    return TFTeam_Unassigned;
  }

}

float SpawnBase_LastCapTime(StringMap base) {

  float base_last_cap_time;
  if (base.GetValue("base_last_cap_time", base_last_cap_time)) {
    return base_last_cap_time;
  } else {
    return 0.0;
  }

}

bool SpawnBase_FindNearby(float pos[3], float radius, ArrayList result) {

  float base_pos[3];
  bool found = false;
  for (int i = 0; i < spawnbases.Length; i++) {
    StringMap base = spawnbases.Get(i);
    SpawnBase_Origin(base, base_pos);
    if (GetVectorDistance(pos, base_pos) < radius) {
      found = true;
      result.Push(base);
    }
  }

  return found;

}

StringMap SpawnBase_FindByIndex(int index) {

  return spawnbases.Get(index);

}

int SpawnBase_Index(StringMap base) {

  return spawnbases.FindValue(base);

}

void SpawnBase_Delete(StringMap base) {

  int index = spawnbases.FindValue(base);
  if (index < 0) {
    Log("Attempted to delete a SpawnBase but could not find its data.");
    return;
  }

  // Delete stuff from the world
  int entity;

  base.GetValue("base_prop", entity);
  if (IsValidEntity(entity)) {
    AcceptEntityInput(entity, "Kill");
  }

  base.GetValue("zone", entity);
  if (IsValidEntity(entity)) {
    AcceptEntityInput(entity, "Kill");
  }

  RemoveFromArray(spawnbases, index);

}


void SpawnBase_Activate(StringMap base, TFTeam team) {

  base.SetValue("team", view_as<int>(team));

  // Change the cap color to the given team
  int base_prop;
  base.GetValue("base_prop", base_prop);
  if (IsValidEntity(base_prop)) {
    int team_int = view_as<int>(team) - 1;
    if (team_int < 0) { team_int = 0; }
    SetVariantInt(team_int);
    AcceptEntityInput(base_prop, "skin");
  } else {
    Log("ERROR: Could not find spawnbase cap.");
  }

  // Update our last capture time
  base.SetValue("base_last_cap_time", GetGameTime());

  if (team != TFTeam_Unassigned) {

    // Set ownership of capture zone if we're owned
    int zone;
    if (base.GetValue("capturezone", zone) && IsValidEntity(zone)) {
      SetVariantInt(view_as<int>(Team_EnemyTeam(team)));
      AcceptEntityInput(zone, "SetTeam");
    }

    // Set ownership of the observer point
    int observer;
    if (base.GetValue("observer", observer) && IsValidEntity(observer)) {
      SetEntProp(observer, Prop_Data, "m_iTeamNum", view_as<int>(team));
    }

    // Give the team some more time if they aren't the dominant team
    if (Game_CountCapPoints() > 0 && dominant_team == Team_EnemyTeam(team)) {
      RoundTimer_AddTime(win_timer, GetConVarInt(cvar_spawnpoint_extend_time), GetConVarInt(cvar_max_time));
    }

  }

  int base_id = SpawnBase_Index(base);

  // Get origin
  float origin[3];
  SpawnBase_Origin(base, origin);

  // Create spawn timer.
  // In future, this may replace the point model altogether and save us an entity.
  int respawn_timer;
  if (!base.GetValue("respawn_timer", respawn_timer) || !IsValidEntity(respawn_timer)) {

    char team_str[4];
    IntToString(view_as<int>(team), team_str, sizeof(team_str));

    char return_time_str[4];
    IntToString(SpawnBase_TeamSpawnTime(team, true), return_time_str, sizeof(return_time_str));

    respawn_timer = CreateEntityByName("item_teamflag");

    DispatchKeyValueVector(respawn_timer, "origin", origin);

    DispatchKeyValue(respawn_timer, "GameType", "3"); // Removes notifications
    DispatchKeyValue(respawn_timer, "flag_model", MODEL_BASE);
    DispatchKeyValue(respawn_timer, "TeamNum", team_str);
    DispatchKeyValue(respawn_timer, "ReturnTime", return_time_str);

    SDKHook(respawn_timer, SDKHook_StartTouch, SpawnBase_BlockFlagTouch);
    SDKHook(respawn_timer, SDKHook_Touch, SpawnBase_BlockFlagTouch);
    HookSingleEntityOutput(respawn_timer, "OnReturn", SpawnBase_SpawnPlayer);

    // Keep our skin the same color as the base itself.
   Entity_AddFormattedOutput(respawn_timer, "OnReturn !self:skin:%d:0:-1", view_as<int>(team) - 1);

    DispatchSpawn(respawn_timer);
    ActivateEntity(respawn_timer);

    SetVariantInt(view_as<int>(team) - 1);
    AcceptEntityInput(respawn_timer, "skin");

    base.SetValue("respawn_timer", respawn_timer);

  }

  // Put new entities slightly above the origin
  origin[2] += 4;

  // Create dispenser bounds
  int bounds;
  char bounds_name[32];
  if (!base.GetValue("disp_bounds", bounds) || !IsValidEntity(bounds)) {

    Format(bounds_name, sizeof(bounds_name), "base%02d_bounds", base_id);
    bounds = CreateEntityByName("dispenser_touch_trigger");
    DispatchKeyValueVector(bounds, "origin", origin);
    DispatchKeyValue(bounds, "targetname", bounds_name);
    DispatchSpawn(bounds);
    ActivateEntity(bounds);

    // Set dispenser bounds size and collision
    // This should be a radius, not a box, but we'll handle that with trigger trickery later
    SetEntityModel(bounds, MODEL_NULL);
    float min_bounds[3];
    float max_bounds[3];
    min_bounds[0] = -SPAWNBASE_DISP_SIZE/2;
    min_bounds[1] = -SPAWNBASE_DISP_SIZE/2;
    min_bounds[2] = 0.0;
    max_bounds[0] = SPAWNBASE_DISP_SIZE/2;
    max_bounds[1] = SPAWNBASE_DISP_SIZE/2;
    max_bounds[2] = SPAWNBASE_DISP_SIZE;
    Entity_SetMinMaxSize(bounds, min_bounds, max_bounds);
    Entity_SetSolidType(bounds, SOLID_BBOX);
    SetEntityRenderMode(bounds, RENDER_NONE);

    base.SetValue("disp_bounds", bounds);

  } else {

    Entity_GetName(bounds, bounds_name, sizeof(bounds_name));

  }

  // Create dispenser
  int dispenser;
  if (!base.GetValue("dispenser", dispenser) || !IsValidEntity(dispenser)) {

    dispenser = CreateEntityByName("mapobj_cart_dispenser");
    DispatchKeyValueVector(dispenser, "origin", origin);
    char team_str[4];
    IntToString(view_as<int>(team), team_str, sizeof(team_str));
    DispatchKeyValue(dispenser, "TeamNum", team_str);
    char dispenser_name[32];
    Format(dispenser_name, sizeof(dispenser_name), "base%02d_dispenser", base_id);
    DispatchKeyValue(dispenser, "targetname", dispenser_name);
    DispatchKeyValue(dispenser, "spawnflags", "2");
    DispatchKeyValue(dispenser, "touch_trigger", bounds_name);
    DispatchSpawn(dispenser);
    ActivateEntity(dispenser);

    base.SetValue("dispenser", dispenser);

  }

  // Set dispenser level
  SetVariantInt(3);
  AcceptEntityInput(dispenser, "SetDispenserLevel");

  // Find and disable any nearby drops - they are now redundant
  int pickup = -1;
  for (int i = 0; i < sizeof(map_pickups); i++) {

    pickup = -1;

    while ((pickup = FindEntityByClassname(pickup, map_pickups[i])) != -1) {
      if (GetEntProp(pickup, Prop_Data, "m_bAutoMaterialize") > 0
          && Entity_GetDistance(pickup, dispenser) < 128.0) {
        AcceptEntityInput(pickup, "Disable");
      }
    }

  }

  CreateTimer(0.1, SpawnBase_ResetRespawnTimer, base);

}

void SpawnBase_Disable(StringMap base) {

  // Set the base skin back to neutral
  int base_prop;
  if (base.GetValue("base_prop", base_prop)) {
    SetVariantInt(0);
    AcceptEntityInput(base_prop, "skin");
  }

  // Reset internal team owner
  base.SetValue("team", 0);

  // Delete every entity associated with the active base
  int disp_bounds;
  if (base.GetValue("disp_bounds", disp_bounds) && IsValidEntity(disp_bounds)) {
    AcceptEntityInput(disp_bounds, "Kill");
  }
  base.Remove("disp_bounds");

  int dispenser;
  if (base.GetValue("dispenser", dispenser) && IsValidEntity(dispenser)) {
    AcceptEntityInput(dispenser, "Kill");
  }
  base.Remove("dispenser");

  int respawn_timer;
  if (base.GetValue("respawn_timer", respawn_timer) && IsValidEntity(respawn_timer)) {
    AcceptEntityInput(respawn_timer, "Kill");
  }
  base.Remove("respawn_timer");

  // Reset ownership of the capture area.
  int zone;
  if (base.GetValue("capturezone", zone) && IsValidEntity(zone)) {
    SetVariantInt(0);
    AcceptEntityInput(zone, "SetTeam");
  }

}

void SpawnBase_SetTeamCanCap(StringMap base, TFTeam team, bool can_cap) {

  int zone;
  base.GetValue("capturezone", zone);

  TFTeam zone_owner = view_as<TFTeam>(GetEntProp(zone, Prop_Data, "m_iTeamNum"));

  if (can_cap) {

    if (zone_owner == Team_EnemyTeam(team)) {
      SetVariantInt(0);
      AcceptEntityInput(zone, "SetTeam");
    }

  } else {

    if (zone_owner == TFTeam_Unassigned) {
      SetVariantInt(view_as<int>(Team_EnemyTeam(team)));
      AcceptEntityInput(zone, "SetTeam");
    }

  }

}

int SpawnBase_TeamSpawnTime(TFTeam team, bool new_base = false) {

  int spawn_time = GetConVarInt(cvar_spawn_time) - 5;
  for (int i = 0; i < SpawnBase_Count(); i++) {
    StringMap base = SpawnBase_FindByIndex(i);
    if (SpawnBase_Owner(base) == team) {
      spawn_time += 5;
    }
  }
  if (new_base) spawn_time += 5;

  return spawn_time;

}

void SpawnBase_UpdateAllBases() {

  // Only perform dynamic base updates if there isn't a control point available.
  if (Game_CountCapPoints() > 0) { return; }

  for (int i = 0; i < SpawnBase_Count(); i++) {
    StringMap base = SpawnBase_FindByIndex(i);

    // Don't bother with this base if no team owns it.
    TFTeam team = SpawnBase_Owner(base);
    if (team != TFTeam_Red && team != TFTeam_Blue) {
      continue; // Cappable by both teams anyway
    }

    // Bases need to warm up before being recappable.
    float base_last_cap_time = SpawnBase_LastCapTime(base);
    if (GetGameTime() - base_last_cap_time < 60.0) {
      SpawnBase_SetTeamCanCap(base, team, false);
      continue;
    }

    // Exclude this base from being recappable if the entire team is already up.
    if (Team_CountAlivePlayers(team) == Team_CountPlayers(team)) {
      SpawnBase_SetTeamCanCap(base, team, false);
      continue;
    }

    // Otherwise, this base is recappable - set it as such and emit a tempent.
    SpawnBase_SetTeamCanCap(base, team, true);

    float origin[3];
    SpawnBase_Origin(base, origin);

    // Creates a "wave" effect by offsetting the height a tiny amount.
    // (Why the hell can't Pawn manage calculating a float modulo float?)
    float time_offset = GetGameTime() - (RoundToFloor(GetGameTime()/2.0) * 2);
    origin[2] = origin[2] + 2.0 + 2.0 * Sine(2 * PI * (time_offset / 2.0));

    // Set ring color.
    int color[] = { 255, 255, 255, 255 };
    if (team == TFTeam_Red) {
      color[1] = 0;
      color[2] = 0;
    } else if (team == TFTeam_Blue) {
      color[0] = 0;
      color[1] = 0;
    }

    TE_SetupBeamRingPoint(
      origin,
      92.0,
      128.0,
      model_laser,
      model_halo,
      0,
      0,
      0.5,
      1.0,
      0.0,
      color,
      16,
      0
    );

    TE_SendToAll();

  }

}

public Action SpawnBase_SpawnPlayer(char[] output, int caller, int activator, float delay) {

  // Which base do we belong to?
  bool found = false;
  int respawn_timer;
  StringMap base;
  for (int i = 0; i < spawnbases.Length; i++) {
    base = spawnbases.Get(i);
    if (base.GetValue("respawn_timer", respawn_timer) && respawn_timer == caller) {
      found = true;
      break;
    }
  }

  if (!found) { return Plugin_Continue; }

  TFTeam team = SpawnBase_Owner(base);

  // Find a player to spawn, if any.
  int candidate = -1;
  float earliest_death_time = 0.0;

  for (int client = 1; client <= MaxClients; client++) {
    if (IsValidClient(client) && !IsPlayerAlive(client) && view_as<TFTeam>(GetClientTeam(client)) == team && TF2_GetPlayerClass(client) != TFClass_Unknown && GetEntPropFloat(client, Prop_Data, "m_flDeathTime") < GetGameTime() - (SpawnBase_TeamSpawnTime(team) / 2.0)) {

      if (candidate < 0) {
        candidate = client;
        earliest_death_time = GetEntPropFloat(candidate, Prop_Data, "m_flDeathTime");
      } else {
        if (GetEntPropFloat(client, Prop_Data, "m_flDeathTime") < earliest_death_time) {
          candidate = client;
          earliest_death_time = GetEntPropFloat(candidate, Prop_Data, "m_flDeathTime");
        }
      }

    }

  }

  float origin[3];
  SpawnBase_Origin(base, origin);

  // Spawn a dead player on this team if any exist.
  if (candidate > 0) {

    float angles[3];
    angles[0] = 0.0;
    angles[1] = SpawnBase_Angle(base);
    angles[2] = 0.0;

    Player_RespawnWithEffects(candidate);
    origin[2] += 4.0; // Nudge the player up a bit
    TeleportEntity(candidate, origin, angles, NULL_VECTOR);

    // Telefrag nearby enemies.
    for (int client = 1; client <= MaxClients; client++) {
      if (IsValidClient(client) && IsPlayerAlive(client)
        && GetClientTeam(client) == view_as<int>(Team_EnemyTeam(team))
        && Entity_GetDistanceOrigin(client, origin) < 64.0) {

        SDKHooks_TakeDamage(
          client,
          candidate,
          candidate,
          1000.0,
          DMG_CRUSH
        );

      }
    }

    // Increment team stats
    roundstat_players_respawned[view_as<int>(team) - 2] += 1;

    // If this team was losing, give them some time to do something
    if (Game_CountCapPoints() > 0 && dominant_team == Team_EnemyTeam(team)) {
      RoundTimer_AddTime(win_timer, GetConVarInt(cvar_spawnpoint_extend_time), GetConVarInt(cvar_max_time));
    }

    // Play sound effects
    TFTeam enemy_team = Team_EnemyTeam(team);
    Team_EmitSound(TFTeam_Unassigned, SOUND_FRIENDLY_BASE);
    Team_EmitSound(TFTeam_Spectator,  SOUND_FRIENDLY_BASE);
    Team_EmitSound(team,              SOUND_FRIENDLY_BASE);
    Team_EmitSound(enemy_team,        SOUND_ENEMY_BASE);

  // Otherwise, generate sparks.
  } else {

    char spark_sound[32];
    Format(spark_sound, sizeof(spark_sound), "ambient/energy/spark%d.wav", GetRandomInt(1,6));

    EmitAmbientSound(spark_sound, origin);

    float dir[] = { 0.0, 0.0, 2.0 };
    TE_SetupSparks(origin, dir, 2, 3);
    TE_SendToAll();

  }

  CreateTimer(0.1, SpawnBase_ResetRespawnTimer, base);

  return Plugin_Continue;

}

public Action SpawnBase_ResetRespawnTimer(Handle:timer, any:data) {

  StringMap base = view_as<StringMap>(data);
  int flag;
  base.GetValue("respawn_timer", flag);

  if (IsValidEntity(flag)) {

    SetEntProp(flag, Prop_Send, "m_nFlagStatus", TF_FLAGINFO_DROPPED);
    SetVariantInt(SpawnBase_TeamSpawnTime(SpawnBase_Owner(base)));
    AcceptEntityInput(flag, "ShowTimer");

  }

}

public Action SpawnBase_BlockFlagTouch(int flag, int other) {

  return Plugin_Handled;

}
