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

#if defined _respawn_include_map_additions
  #endinput
#endif
#define _respawn_include_map_additions

/**
 * Reset base metadata (e.g. on round start).
 *
 * @noreturn
 */
void MapAdditions_Reset() {

  for (int i = 0; i < 2; i++) {
    team_reactors[i] = -1;
  }
  SpawnBase_Clear();

}

/**
 * Set up or refresh additions.
 *
 * @noreturn
 */
void MapAdditions_LoadFromConfig() {

  // ADDITIONS: Load level configuration

  char path[64];
  MapAdditions_ConfigPath(path, sizeof(path));

  KeyValues config = new KeyValues("MapAdditions");
  if (FileExists(path)) {
    Log("Found MapAdditions configuration file.");
    config.ImportFromFile(path);
  } else {
    Log("File not found: %s!", path);
    // later this may be an insta-return
  }

  // ADDITIONS: Load spawnbases

  bool success = config.JumpToKey("SpawnBase");
  if (success) {
    success = config.GotoFirstSubKey();
    while (success) {
      float pos[3];
      config.GetVector("origin", pos);

      if (GameRules_GetRoundState() < RoundState_Preround) {
        ArrayList others = CreateArray();
        SpawnBase_FindNearby(pos, 512.0, others);
        if (others.Length > 0) {
          Log("WARNING: Two spawnbases are very near to each other. Possible duplicate?");
        }
        delete others;
      }

      SpawnBase_Create(pos);
      success = config.GotoNextKey();
    }
  }

  // Should move to the end of the function
  if (config != INVALID_HANDLE) {
    delete config;
  }

  // ADDITIONS: Spawn reactor cores

  for (int team_num = 2; team_num <= 3; team_num++) {

    // An attempt to fix the "red flag" bug
    if (IsValidEntity(team_reactors[team_num - 2])) {
      SetEntProp(team_reactors[team_num - 2], Prop_Send, "m_bGlowEnabled", 1);
      continue;
    }

    char team_str[4];
    IntToString(team_num, team_str, sizeof(team_str));

    TFTeam team = view_as<TFTeam>(team_num);

    // The vector we want to set up.
    float reactor_pos[3];

    // Check if there's an info_target indicating a flag position.
    int flag = -1;
    if (team == TFTeam_Red) {
      flag = Entity_FindByName("red_flag", "info_target");
    } else if (team == TFTeam_Blue) {
      flag = Entity_FindByName("blue_flag", "info_target");
    }

    if (flag > -1) {

      Entity_GetTrueAbsOrigin(flag, reactor_pos);

      // Delete the current marker's children - it may have extra entities
      // attached or other undesirable things.
      Entity_KillChildren(flag);

    } else {

      float average_spawn_pos[3];
      Game_AveragePlayerSpawn(team_num, average_spawn_pos);

      // Find the info_player_teamspawn nearest to the center of the spawn room.
      int spawn = -1;
      int closest_spawn = -1;
      float spawn_distance;
      float closest_spawn_distance;
      while ((spawn = FindEntityByClassname(spawn, "info_player_teamspawn")) != -1) {

        if (GetEntProp(spawn, Prop_Data, "m_iInitialTeamNum") != team_num) {
          continue;
        }

        spawn_distance = Entity_GetDistanceOrigin(spawn, average_spawn_pos);

        if (closest_spawn < 0 || spawn_distance < closest_spawn_distance) {
          closest_spawn = spawn;
          closest_spawn_distance = spawn_distance;
        }

      }

      if (closest_spawn > 0) {

        Entity_GetTrueAbsOrigin(closest_spawn, reactor_pos);
        AcceptEntityInput(closest_spawn, "Kill");

        // If a player spawned here, force them to spawn somewhere else instead.
        for (int client = 1; client <= MaxClients; client++) {
          if (!IsValidClient(client) || GetClientTeam(client) != team_num) {
            continue;
          }
          if (Entity_GetDistanceOrigin(client, reactor_pos) < 16.0) {
            TF2_RespawnPlayer(client);
          }
        }

      } else {

        Log("Could not find a spawn location for team_num #%i's reactor core!", team_num);
        continue; // Something's gone horribly wrong, get out of here

      }

    }

    int reactor = CreateEntityByName("item_teamflag");
    char reactor_name[64];
    Format(reactor_name, sizeof(reactor_name), "flag_team%d", team_num);
    DispatchKeyValueVector(reactor, "origin", reactor_pos);
    DispatchKeyValue(reactor, "targetname", reactor_name);
    DispatchKeyValue(reactor, "GameType", "0"); // 5 = game crash on carrier death
    DispatchKeyValue(reactor, "trail_effect", "0");
    DispatchKeyValue(reactor, "StartDisabled", "0");

    char return_time[16];
    if (Game_CountCapPoints() > 0) {
      GetConVarString(cvar_return_time, return_time, sizeof(return_time));
    } else {
      GetConVarString(cvar_return_time_ctf, return_time, sizeof(return_time));
    }

    DispatchKeyValue(reactor, "ReturnTime", return_time);

    DispatchSpawn(reactor);
    ActivateEntity(reactor);

    SetEntProp(reactor, Prop_Send, "m_bGlowEnabled", 0);

    TeleportEntity(reactor, reactor_pos, NULL_VECTOR, NULL_VECTOR);
    SetEntityModel(reactor, MODEL_REACTOR);

    SetVariantInt(view_as<int>(Team_EnemyTeam(view_as<TFTeam>(team_num)))); // ugh
    AcceptEntityInput(reactor, "skin");

    SetVariantInt(team_num);
    AcceptEntityInput(reactor, "SetTeam");

    SetVariantString("spin");
    AcceptEntityInput(reactor, "SetAnimation");

    HookSingleEntityOutput(reactor, "OnPickupTeam1", MapAdditions_OnFlagPickup);
    HookSingleEntityOutput(reactor, "OnPickupTeam2", MapAdditions_OnFlagPickup);
    HookSingleEntityOutput(reactor, "OnDrop", MapAdditions_OnFlagDrop);
    HookSingleEntityOutput(reactor, "OnReturn", MapAdditions_OnFlagReturn);
    HookSingleEntityOutput(reactor, "OnCapture", MapAdditions_OnFlagCapture);

    team_reactors[team_num - 2] = reactor;

  }

}

/*
 * Saves the state of in-memory map additions to a reusable configuration file.
 *
 * @noreturn
 */
void MapAdditions_SaveToConfig() {

  KeyValues config = new KeyValues("MapAdditions");

  // MAP ADDITIONS: SpawnBases
  config.JumpToKey("SpawnBase", true);
  for (int i = 0; i < SpawnBase_Count(); i++) {

    StringMap base = SpawnBase_FindByIndex(i);
    if (base == INVALID_HANDLE) { continue; }

    char key_name[16];
    Format(key_name, sizeof(key_name), "SpawnBase%02d", i);
    config.JumpToKey(key_name, true);

    float pos[3];
    SpawnBase_Origin(base, pos);
    config.SetVector("origin", pos);

    config.GoBack();

  }

  // MAP ADDITIONS: Write to file
  char path[64];
  MapAdditions_ConfigPath(path, sizeof(path));
  config.Rewind();
  config.ExportToFile(path);
  delete config;

  Log("Wrote MapAdditions to %s", path);

}

/*
 * Get the configuration file location for the current map.
 *
 * @noreturn
 */
void MapAdditions_ConfigPath(char[] path, int size) {

  char map_name[32];
  GetCurrentMap(map_name, sizeof(map_name));

  Format(path, size, "cfg/respawn/map_additions/%s.cfg", map_name);

}

public MapAdditions_OnFlagPickup(char[] output, caller, activator, float delay) {

  TFTeam owner = TFTeam_Unassigned;
  TFTeam enemy = TFTeam_Unassigned;

  int flag_index = -1;
  for (int i = 0; i < 2; i++) {
    if (caller == team_reactors[i]) {
      flag_index = i;
      owner = view_as<TFTeam>(flag_index + 2);
      enemy = Team_EnemyTeam(owner);
      break;
    }
  }

  if (flag_index < 0) return;

  // Display a message to tell the player they've picked something up.
  int client = GetEntPropEnt(caller, Prop_Data, "m_hOwnerEntity");
  if (IsValidClient(client)) {
    PrintHintText(client, "Use the POWER CORE to charge a team SPAWN POINT!");
  }

  if (team_reactor_is_home[flag_index]) {
    team_reactor_activate_time[flag_index] = GetGameTime() + 3.0;
  } else {
    team_reactor_activate_time[flag_index] = -1.0;
  }

  Team_PlayVO(owner, "RD.EnemyStolen");
  Team_PlayVO(enemy, "RD.TeamStolen");

}

public MapAdditions_OnFlagDrop(char[] output, caller, activator, float delay) {

  TFTeam owner = TFTeam_Unassigned;
  TFTeam enemy = TFTeam_Unassigned;

  int flag_index = -1;
  for (int i = 0; i < 2; i++) {
    if (caller == team_reactors[i]) {
      flag_index = i;
      owner = view_as<TFTeam>(flag_index + 2);
      enemy = Team_EnemyTeam(owner);
      break;
    }
  }

  if (flag_index < 0) return;

  team_reactor_is_home[flag_index] = false;

  if (Game_CountCapPoints() == 0) {

    if (team_reactor_activate_time[flag_index] > GetGameTime()) {

      AcceptEntityInput(caller, "ForceReset");
      return;

    } else if (team_reactor_time_remaining[flag_index] > 0.0) {

      SetEntPropFloat(caller, Prop_Send, "m_flResetTime",
        GetGameTime() + team_reactor_time_remaining[flag_index]);

    }

  }

  Team_PlayVO(owner, "RD.EnemyDropped");
  Team_PlayVO(enemy, "RD.TeamDropped");

}

public MapAdditions_OnFlagReturn(char[] output, caller, activator, float delay) {

  TFTeam owner = TFTeam_Unassigned;
  TFTeam enemy = TFTeam_Unassigned;

  int flag_index = -1;
  for (int i = 0; i < 2; i++) {
    if (caller == team_reactors[i]) {
      flag_index = i;
      owner = view_as<TFTeam>(flag_index + 2);
      enemy = Team_EnemyTeam(owner);
      break;
    }
  }

  if (flag_index < 0) return;

  team_reactor_is_home[flag_index] = true;
  team_reactor_time_remaining[flag_index] = -1.0;

  Team_PlayVO(owner, "RD.EnemyReturned");
  Team_PlayVO(enemy, "RD.TeamReturned");

  if (Game_CountCapPoints() == 0 &&
      GetGameTime() >= team_reactor_activate_time[flag_index]) {

    int num_respawned = Team_RespawnWithEffects(owner);
    if (num_respawned > 0) {
      float origin[3];
      Entity_GetTrueAbsOrigin(caller, origin);
      TeleportEntity(lightning, origin, NULL_VECTOR, NULL_VECTOR);
      AcceptEntityInput(lightning, "FireUser1");
    }

  }

}

public MapAdditions_OnFlagCapture(char[] output, caller, activator, float delay) {

  TFTeam owner = TFTeam_Unassigned;
  TFTeam enemy = TFTeam_Unassigned;

  int flag_index = -1;
  for (int i = 0; i < 2; i++) {
    if (caller == team_reactors[i]) {
      flag_index = i;
      owner = view_as<TFTeam>(flag_index + 2);
      enemy = Team_EnemyTeam(owner);
      break;
    }
  }

  if (flag_index < 0) return;

  team_reactor_is_home[flag_index] = true;
  team_reactor_time_remaining[flag_index] = -1.0;

  Team_PlayVO(owner, "RD.EnemyCaptured");
  Team_PlayVO(enemy, "RD.TeamCaptured");
  SetTeamScore(view_as<int>(enemy), GetTeamScore(view_as<int>(enemy)) - 1);

}
