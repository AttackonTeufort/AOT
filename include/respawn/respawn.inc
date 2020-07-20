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

#if defined _respawn_include_respawn
  #endinput
#endif
#define _respawn_include_respawn

/**
 * Prints a formatted log message to the console.
 *
 * @noreturn
 */
public Log(const String:to_log[], any:...) {

  if (GetConVarInt(cvar_logging) != 1) {
    return;
  }

  new String:prefixed_string[512];
  new String:log_string[512];
  prefixed_string = "[Arena: Respawn] ";
  StrCat(prefixed_string, sizeof(prefixed_string), to_log);
  VFormat(log_string, sizeof(log_string), prefixed_string, 2);

  PrintToServer(log_string);

}

/**
 * Checks if Arena: Respawn is currently enabled.
 *
 * @noreturn
 */
stock Respawn_Enabled() {

  // If we are not in Arena mode, we should not be enabled.
  if (!GetConVarInt(cvar_arena)) {
    return false;

  // Don't run Arena: Respawn on multicap maps.
  } else if (Game_CountCapPoints() > 1) {
    return false;

  // Otherwise, check ars_enable to find out.
  } else if (GetConVarInt(cvar_plugin_enabled) <= 0) {
    return false;

  } else {
    return true;

  }

}

/**
 * Checks if we're currently using special balance rules.
 * Balance rules include:
 * - Health pack drop on dominant team player killed
 * - Player trails on dominant team members
 * - Disable capture blocking
 *
 * @return bool True if balance rules are active
 */
bool Respawn_BalanceRules() {

  int rules = GetConVarInt(cvar_balance_rules);
  if (rules == 2) {
    return true;
  } else if (rules == 1) {
    if (SpawnBase_BasesEnabled()) {
      return false;
    } else {
      return true;
    }
  } else {
    return false;
  }

}

/**
 * Resets per-round tracking variables.
 *
 * @noreturn
 */
stock Respawn_ResetRoundState() {

  for (new i = 0; i <= MaxClients; i++) {
    last_cap_time = GetGameTime();
  }

  // Reset point owner.
  cap_owner = TFTeam_Unassigned;

  // Reset dominant team and player trails.
  dominant_team = TFTeam_Unassigned;

}

/**
 * Modifies Control Point behavior for Arena: Respawn.
 * Changes the capture rate to the time indicated by the ars_cap_time convar, adds particle effects, and prevents round
 * win upon a single point capture.
 *
 * @noreturn
 */
stock Respawn_SetupCapPoints() {

  if (cap_master > -1) {
    SetEntProp(cap_master, Prop_Data, "m_iInvalidCapWinner", 1);
  }

  new cap_area = -1;
  new cap_point;
  new point_index;

  while ((cap_area = FindEntityByClassname(cap_area, "trigger_capture_area")) != -1) {

    // Set the capture time for this cap_area.
    CapArea_SetCaptureTime(cap_area);

    // Find the exact position of the cap point.
    cap_point = CapArea_GetControlPoint(cap_area);
    decl Float:position[3];
    Entity_GetTrueAbsOrigin(cap_point, position);

    // Find or assign this point a name.
    new String:cap_point_name[64];
    Entity_GetName(cap_point, cap_point_name, sizeof(cap_point_name));

    point_index = CapPoint_GetIndex(cap_point);
    if (StrEqual("", cap_point_name)) {
      Format(cap_point_name, sizeof(cap_point_name), "cap_point_%d", point_index);
      Entity_SetName(cap_point, cap_point_name);
    }

  }

}

stock Respawn_SetupLightning() {

  lightning = CreateEntityByName("info_particle_system");

  DispatchKeyValue(lightning, "targetname", "lightning_particle");
  DispatchKeyValue(lightning, "effect_name", "drg_wrenchmotron_teleport");
  Entity_AddOutput(lightning, "OnUser1 !self:Start::0:-1");
  Entity_AddOutput(lightning, "OnUser1 !self:Stop::2:-1");

  DispatchSpawn(lightning);
  ActivateEntity(lightning);

  if (!GetConVarBool(cvar_disable_shake)) {

    int shake = CreateEntityByName("env_shake");

    DispatchKeyValue(shake, "targetname", "lightning_shake");
    DispatchKeyValue(shake, "amplitude", "16");
    DispatchKeyValue(shake, "radius", "500");
    DispatchKeyValue(shake, "duration", "1");
    DispatchKeyValue(shake, "spawnflags", "5"); // A global shake that also applies to players in the air.
    DispatchKeyValueFloat(shake, "frequency", 150.0);

    Entity_AddOutput(lightning, "OnUser1 lightning_shake:StartShake::0:-1");
    Entity_AddOutput(lightning, "OnUser1 lightning_shake:StopShake::0:-1");

    Entity_SetParent(shake, lightning);

    DispatchSpawn(shake);
    ActivateEntity(shake);

  }

}

/**
 * Sets up a team_round_timer tied to the map's team_control_point, which will reset after 50 seconds.
 * This allows double capping to force a win in case of a stalemate or hiding players.
 *
 * @noreturn
 */
stock Respawn_CreateCapTimer() {

  new timer = Entity_FindByName("team_win_timer", "team_round_timer");
  if (timer > 0) {
    Log("team_win_timer already exists; refusing to re-create.");
    return;
  }

  win_timer = CreateEntityByName("team_round_timer");
  if (win_timer < 0) {
    SetFailState("Failed to create team_round_timer!");
    return;
  }

  DispatchKeyValue(win_timer, "targetname", "team_win_timer");
  DispatchKeyValue(win_timer, "StartDisabled", "1");
  DispatchKeyValue(win_timer, "show_in_hud", "1");
  DispatchKeyValue(win_timer, "start_paused", "0");
  DispatchKeyValue(win_timer, "auto_countdown", "0");

  decl String:value[8];

  IntToString(GetConVarInt(cvar_start_time), value, sizeof(value));
  DispatchKeyValue(win_timer, "timer_length", value);

  IntToString(GetConVarInt(cvar_max_time), value, sizeof(value));
  DispatchKeyValue(win_timer, "max_length", value);

  DispatchSpawn(win_timer);

  Entity_AddOutput(win_timer, "On10SecRemain tf_gamerules:PlayVO:Announcer.RoundEnds10seconds:0:-1");
  Entity_AddOutput(win_timer, "On5SecRemain tf_gamerules:PlayVO:Announcer.RoundEnds5seconds:0:-1");
  Entity_AddOutput(win_timer, "On4SecRemain tf_gamerules:PlayVO:Announcer.RoundEnds4seconds:0:-1");
  Entity_AddOutput(win_timer, "On3SecRemain tf_gamerules:PlayVO:Announcer.RoundEnds3seconds:0:-1");
  Entity_AddOutput(win_timer, "On2SecRemain tf_gamerules:PlayVO:Announcer.RoundEnds2seconds:0:-1");
  Entity_AddOutput(win_timer, "On1SecRemain tf_gamerules:PlayVO:Announcer.RoundEnds1seconds:0:-1");

  // Avoid CTF overtime - hacky but it beats requiring a Stripper config for tf_gamerules
  Entity_AddOutput(win_timer, "On1SecRemain item_teamflag:Disable::0.95:-1");
  Entity_AddOutput(win_timer, "On1SecRemain item_teamflag:Enable::1.05:-1");

  new cap_point = FindEntityByClassname(cap_point, "team_control_point");

  if (cap_point < 0) return;

  new String:cap_point_name[64];
  Entity_GetName(cap_point, cap_point_name, sizeof(cap_point_name));

}

/*
 * Makes all spawn doors on the map untriggerable.
 *
 * @noreturn
 */
stock Respawn_LockSpawnDoors() {

  new filter = -1;
  while ((filter = FindEntityByClassname(filter, "filter_activator_tfteam")) != -1) {
    Entity_SetKeyValue(filter, "TeamNum", 0);
    Entity_SetKeyValue(filter, "negated", 0);
  }

}

/*
 * Opens all standard spawn doors.
 * Makes all non-standard spawn doors on the map triggerable by both teams.
 *
 * @noreturn
 */
stock Respawn_UnlockSpawnDoors() {

  new filter = -1;
  while ((filter = FindEntityByClassname(filter, "filter_activator_tfteam")) != -1) {
    Entity_SetKeyValue(filter, "TeamNum", 0);
    Entity_SetKeyValue(filter, "negated", 1);
  }

  // Find trigger_multiples that are likely to be spawn door triggers, and func_doors that
  // are likely to be spawn doors.

  new trigger = -1;
  new door = -1;
  new prop = -1;
  new String:filter_name[64];

  while ((trigger = FindEntityByClassname(trigger, "trigger_multiple")) != -1) {

    GetEntPropString(trigger, Prop_Data, "m_iFilterName", filter_name, sizeof(filter_name));

    // If this trigger_multiple has a team filter, it is likely to be a spawn door trigger.
    if (!StrEqual(filter_name, "")) {

      // To verify, loop through the func_doors and see if any are contained within the trigger.
      door = -1;
      while ((door = FindEntityByClassname(door, "func_door")) != -1) {

        // If there is a func_door in the trigger, this is definitely a spawn door.
        if (Entity_Intersect(door, trigger)) {

          // Open the spawn door.
          AcceptEntityInput(door, "Open");

          // Disable the trigger_multiple to prevent it from closing the door.
          AcceptEntityInput(trigger, "Disable");

          // Search for any prop_dynamics also within the trigger bounds, and try to set an open animation.
          // If none exists, this is harmless.
          prop = -1;
          while ((prop = FindEntityByClassname(prop, "prop_dynamic")) != -1) {

            if (Entity_Intersect(prop, trigger)) {
              SetVariantString("open");
              AcceptEntityInput(prop, "SetAnimation");
            }

          }

        }

      }

    }

  }

}

/**
 * Decreases health pickups on non-Arena maps.
 *
 * @noreturn
 */
stock Respawn_SetupHealthKits() {

  decl String:map_name[64];
  GetCurrentMap(map_name, sizeof(map_name));

  new Float:red_spawn[3];
  new Float:blu_spawn[3];
  new Float:red_distance;
  new Float:blu_distance;
  new Float:point_distance;

  Game_AveragePlayerSpawn(_:TFTeam_Red, red_spawn);
  Game_AveragePlayerSpawn(_:TFTeam_Blue, blu_spawn);

  // If this is an Arena map, assume the mapper knew what they were doing and
  // leave it alone.
  if (strncmp(map_name, "arena_", 6) != 0) {

    // If a large healthkit is present, downgrade all healthkits by a factor of one.
    if (Game_CountEntities("item_healthkit_full") > 0) {

      Game_ReplaceEntities("item_healthkit_medium", "item_healthkit_small");
      Game_ReplaceEntities("item_healthkit_full", "item_healthkit_medium");

    // If there are too many medium healthkits, downgrade all healthkits in non-contested areas.
    } else if (Game_CountEntities("item_healthkit_medium") > 2) {

      new pack = -1;

      while ((pack = FindEntityByClassname(pack, "item_healthkit_medium")) != -1) {

        red_distance = Entity_GetDistanceOrigin(pack, red_spawn);
        blu_distance = Entity_GetDistanceOrigin(pack, blu_spawn);

        if (FloatAbs(red_distance - blu_distance) >= 512.0) {
          Entity_ReplaceWith(pack, "item_healthkit_small");
        }

      }

    }

  }

  // If we reach this stage and there are no medium healthkits, even if this is an Arena map,
  // search for small healthkits in contested areas and upgrade the one furthest from the point.
  if (Game_CountEntities("item_healthkit_medium", false) < 1) {

    // If there is exactly one healthkit, we can skip all the calculations and upgrade that.
    // If that healthkit is not in a balanced area, that's the map's fault!
    if (Game_CountEntities("item_healthkit_small", false) == 1) {

      Entity_ReplaceWith(FindEntityByClassname(-1, "item_healthkit_small"), "item_healthkit_medium");

    // Otherwise, find an appropriate pill to upgrade.
    } else {

      new pill = -1;
      new otherpill = -1;
      new pill_to_upgrade = -1;
      new control_point = CapPoint_FindByIndex(0);
      new bool:bad_pill = false;

      while ((pill = FindEntityByClassname(pill, "item_healthkit_small")) != -1) {

        red_distance = Entity_GetDistanceOrigin(pill, red_spawn);
        blu_distance = Entity_GetDistanceOrigin(pill, blu_spawn);

        // If this pill is equidistant from both spawns, it's a good candidate!
        if (FloatAbs(red_distance - blu_distance) < 512.0) {

          // However, if another pill exists that is the same distance away from the control
          // point as this one is, and which is ALSO equidistant from spawn, upgrading this pill
          // would make the map lopsided - so mark it as a bad location for an upgrade.
          otherpill = -1;
          bad_pill = false;
          point_distance = Entity_GetDistance(pill, control_point);
          while ((otherpill = FindEntityByClassname(otherpill, "item_healthkit_small")) != -1) {
            if (otherpill == pill
                || FloatAbs(Entity_GetDistanceOrigin(otherpill, red_spawn) -
                   Entity_GetDistanceOrigin(otherpill, blu_spawn)) >= 512.0) {
              continue;
            }
            if (FloatAbs(Entity_GetDistance(otherpill, control_point) - point_distance) < 256.0) {
              bad_pill = true;
              break;
            }
          }

          // If this is not a bad pill location, and it is further from the point than the
          // previous candidate, name this pill as the most likely candidate.
          if (!bad_pill && (pill_to_upgrade == -1
            || Entity_GetDistance(pill, control_point) > Entity_GetDistance(pill_to_upgrade, control_point))) {
            pill_to_upgrade = pill;
          }
        }

      }

      if (pill_to_upgrade > 0) {
        Entity_ReplaceWith(pill_to_upgrade, "item_healthkit_medium");
      }

    }

  }

}

/**
 * Updates the owner of the capture point on Arena maps.
 * Rules:
 * - If both teams are even, the point is netural.
 * - If one team has more alive players than the other, the point switches to that team.
 * - If there is no one available to respawn on either team, the point is locked.
 *
 * @return If the point has become locked as a result.
 */
stock bool:Respawn_UpdateCapOwner(dead_client = -1) {

  if (!arena_round_started || Game_CountCapPoints() < 1) return false;

  // Don't change the point owner if we're letting this capture decide the game.
  new TFTeam:invalid_winner = TFTeam:GetEntProp(cap_master, Prop_Data, "m_iInvalidCapWinner");
  if (_:dominant_team > 1 && (invalid_winner == TFTeam_Unassigned || invalid_winner == Team_EnemyTeam(dominant_team))) {
    return false;
  }

  new cap_area = CapArea_FindByIndex(0);
  new bool:enable_timer = true;

  // First, determine who the new point owner should be.
  new red_players = Team_CountAlivePlayers(TFTeam_Red, dead_client);
  new blu_players = Team_CountAlivePlayers(TFTeam_Blue, dead_client);

  new bool:red_all_alive = true;
  new bool:blu_all_alive = true;

  for (new i = 1; i <= MaxClients; i++) {
    if (IsValidClient(i) && (!IsPlayerAlive(i) || i == dead_client)) {
      if (TFTeam:GetClientTeam(i) == TFTeam_Red) {
        red_all_alive = false;
      } else if (TFTeam:GetClientTeam(i) == TFTeam_Blue) {
        blu_all_alive = false;
      }
    }
  }

  // If one team has a player advantage over the other, make them the dominant team.
  new bool:locked = false;
  new TFTeam:old_dominant_team = dominant_team;
  if (red_players > blu_players) {
    dominant_team = TFTeam_Red;
    locked = blu_all_alive;
  } else if (blu_players > red_players) {
    dominant_team = TFTeam_Blue;
    locked = red_all_alive;

  // Special case, if teams are even, do not change the dominant team unless both teams are completely up.
  } else if (red_all_alive && blu_all_alive) {
    dominant_team = TFTeam_Unassigned;
    locked = true;
  } else {
    if (dominant_team == TFTeam_Unassigned) {
      if (!blu_all_alive) {
        dominant_team = TFTeam_Blue;
      } else if (!red_all_alive) {
        dominant_team = TFTeam_Red;
      }
    }
    switch (dominant_team) {
      case TFTeam_Red:  locked = blu_all_alive;
      case TFTeam_Blue: locked = red_all_alive;
    }
  }

  // Lock/Unlock the central control point. Locked points should not have a (visible) timer.
  if (locked) {

    enable_timer = false;

    // Only perform the actual lock if we are not in failsafe mode.
    if (GetEntProp(cap_master, Prop_Data, "m_iInvalidCapWinner") == 1) {

      CapArea_Lock(cap_area);

      if (failsafe_timer == INVALID_HANDLE) {
        failsafe_timer = CreateTimer(60.0, Timer_FailsafePointUnlock);
      }

    }

  } else {

    if (cap_relay > 0) {
      AcceptEntityInput(cap_relay, "Trigger");
      cap_relay = -1;
    }

    CapArea_Unlock(cap_area);

    if (failsafe_timer != INVALID_HANDLE) {
      CloseHandle(failsafe_timer);
      failsafe_timer = INVALID_HANDLE;
    }

    // Prevent the next capture from letting the team win.
    SetEntProp(cap_master, Prop_Data, "m_iInvalidCapWinner", 1);

  }

  // Update the point owner and the dominant team if it has changed, OR if the point has the wrong team assigned.
  if (dominant_team != old_dominant_team || Objective_GetPointOwner(0) != dominant_team) {
    CapArea_SetOwner(cap_area, dominant_team);
    Respawn_UpdateDominantTeam(dominant_team);
  }

  // Restart the timer, if applicable.
  new timer = Entity_FindByName("team_win_timer");
  if (timer > 0) {
    if (enable_timer && Objective_GetPointOwner(0) != TFTeam_Unassigned && GetEntProp(timer, Prop_Data, "m_bIsDisabled")) {
      AcceptEntityInput(timer, "Enable");
      SetVariantInt(GetConVarInt(cvar_start_time));
      AcceptEntityInput(timer, "SetTime");
      SetVariantInt(1);
      AcceptEntityInput(timer, "ShowInHUD");
    } else if (!enable_timer) {
      AcceptEntityInput(timer, "Disable");
    }
  }

  // Set the capture time.
  CapArea_SetCaptureTime(cap_area, dominant_team);

  return locked;

}

/**
 * Updates the effects on the dominant team.
 *
 * @param team             Index of the dominant team, or 0 for none (teams are even).
 * @noreturn
 */
stock Respawn_UpdateDominantTeam(TFTeam:team) {

  dominant_team = team;

  Respawn_UpdatePlayerTrails();

  // If we've only just kicked off the round, don't fire the theatrics.
  if (GetGameTime() - last_arena_round_start < 1.0) {
    return;
  }

  // Visual effects.
  if (IsValidEntity(lightning)) {
    float origin[3];
    int point = CapPoint_FindByIndex(0);
    if (point) {
      Entity_GetTrueAbsOrigin(CapPoint_FindByIndex(0), origin);
      TeleportEntity(lightning, origin, NULL_VECTOR, NULL_VECTOR);
      AcceptEntityInput(lightning, "FireUser1");
    }
  }

  // Audio effects.
  if (GetRandomInt(0,1)) {
    EmitSoundToAll(SOUND_POINT_CAP);
  } else {
    EmitSoundToAll(SOUND_POINT_CHANGE);
  }

  // Announce to chat.
  if (dominant_team == TFTeam_Unassigned) {
    CPrintToChatAll("{titangreen}Teams have been reset!");
  } else if (dominant_team == TFTeam_Red) {
    CPrintToChatAll("{red}RED{titanwhite} is now the dominant team!");
  } else if (dominant_team == TFTeam_Blue) {
    CPrintToChatAll("{blue}BLU{titanwhite} is now the dominant team!");
  }

}

/**
 * Updates the trails based on which team is dominant.
 *
 * @noreturn
 */
stock Respawn_UpdatePlayerTrails() {

  for (new i = 1; i <= MaxClients; i++) {
    if (IsValidClient(i) && IsValidEntity(player_trail[i])) {
      if (Respawn_BalanceRules() && TFTeam:GetClientTeam(i) == dominant_team && !TF2_IsPlayerInCondition(i, TFCond_Cloaked) && !TF2_IsPlayerInCondition(i, TFCond_Disguised)) {
        AcceptEntityInput(player_trail[i], "Start");
      } else {
        AcceptEntityInput(player_trail[i], "Stop");
      }
    }
  }

}

/**
 * Hooks start/stop/continuous touch on trigger_capture_areas.
 * Used to disable point capture blocking.
 *
 * @noreturn
 */
stock Respawn_HookCapAreas() {

  new trigger = -1;
  while ((trigger = FindEntityByClassname(trigger, "trigger_capture_area")) != -1) {

    SDKUnhook(trigger, SDKHook_Touch, OnTouchCapArea);
    SDKHook(trigger, SDKHook_Touch, OnTouchCapArea);

    SDKUnhook(trigger, SDKHook_StartTouch, OnStartTouchCapArea);
    SDKHook(trigger, SDKHook_StartTouch, OnStartTouchCapArea);

    SDKUnhook(trigger, SDKHook_EndTouch, OnEndTouchCapArea);
    SDKHook(trigger, SDKHook_EndTouch, OnEndTouchCapArea);

  }

}

/*
 * Checks if we should be in overtime and attempts to end it if we should
 * no longer be in overtime.
 *
 * @return True if we should be in overtime, false otherwise.
 */
stock bool Respawn_CheckOvertime() {

  if (!GameRules_GetProp("m_bInOvertime")) return false;

  if (Game_CountCapPoints() > 0 && Objective_PointHasCapTime(0)) {

    return true;

  } else {

    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1) {
      AcceptEntityInput(flag, "Disable");
    }

    return false;

  }

}
