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

#if defined _respawn_include_timers
  #endinput
#endif
#define _respawn_include_timers

// Displays a welcome message.
public Action:Timer_Credits(Handle:timer, any:client) {

  if (!IsValidClient(client)) {
    return;
  }

  Client_PrintToChat(client, true, "This server is running {G}Arena: Respawn v%s{N} by {G}awk{N}.", PLUGIN_VERSION);
  Client_PrintToChat(client, true, "For news and updates, join the official steam group at {G}http://awk.space/respawn{N}.");

}

// Forces a player to respawn, even if they are already alive.
public Action:Timer_RespawnPlayer(Handle:timer, any:client) {

  if (IsValidClient(client)) {

    TF2_RespawnPlayer(client);
  }

}

// Regenerates a player.
public Action:Timer_RegeneratePlayer(Handle:timer, any:client) {

  if (!IsValidClient(client)) { return; }

  TF2_RegeneratePlayer(client);

}

// Draws team health on the HUD.
public Action:Timer_DrawTeamHealth(Handle:timer) {

  if (!Respawn_Enabled()) return;

  new team_health[2];
  new team_health_max[2];
  new team;

  for (new i = 1; i <= MaxClients; i++) {

    if (IsValidClient(i)) {
      team = GetClientTeam(i);
      if (team > 1) {
        team_health[team - 2] += Entity_GetHealth(i);
        team_health_max[team - 2] += Entity_GetMaxHealth(i);
      }
    }

  }

  for (new i = 0; i < 2; i++) {
    if (team_health_max[i] <= 0) {
      team_health_percent[i] = 0;
    } else {
      team_health_percent[i] = RoundToFloor((float(team_health[i]) / float(team_health_max[i])) * 100.0);
    }
  }

  for (new i = 1; i <= MaxClients; i++) {

    if (IsValidClient(i)) {

      SetHudTextParams(0.14, 0.90, 2.0, 255, 255, 255, 255);

      if (GetClientTeam(i) == _:TFTeam_Blue) {
        ShowSyncHudText(i, team_health_hud, "BLU health: %d%%\nRED health: %d%",
          team_health_percent[1], team_health_percent[0]);
      } else {
        ShowSyncHudText(i, team_health_hud, "RED health: %d%%\nBLU health: %d%",
          team_health_percent[0], team_health_percent[1]);
      }

    }

  }

}

// Checks the team balance and reacts accordingly.
public Action:Timer_CheckTeams(Handle:timer) {

  if (!Respawn_Enabled()) return;

  // If we're not in an active Arena round, do nothing.
  // This is to avoid conflicting with the Arena balance logic.
  if (!arena_round_started) return;

  // If we're not using the Arena queue, do nothing.
  if (!GetConVarBool(cvar_use_arena_queue)) return;

  // Otherwise, check the number of players on either team.
  new TFTeam:team = TFTeam_Unassigned;
  new red_players = Team_CountPlayers(TFTeam_Red);
  new blu_players = Team_CountPlayers(TFTeam_Blue);

  if (red_players > blu_players) {
    team = TFTeam_Blue;
  } else if (blu_players > red_players) {
    team = TFTeam_Red;
  } else {
    team = TFTeam:GetRandomInt(_:TFTeam_Red, _:TFTeam_Blue);
  }

  // Add players until both teams are even, then in batches specified by the configuration variable.
  new threshold = GetConVarInt(cvar_add_from_queue_threshold);
  for (new i = 0; i <= MaxClients; i++) {

    if (IsValidClient(i) && Player_InArenaQueue(i) && TF2_GetPlayerClass(i) != TFClass_Unknown && (!(red_players == blu_players) || Game_PlayersInQueue() >= threshold)) {

      ChangeClientTeam(i, _:team);
      if (GetGameTime() - last_arena_round_start < 1.0) TF2_RespawnPlayer(i);

      switch (team) {
        case TFTeam_Red:  red_players++;
        case TFTeam_Blue: blu_players++;
      }

      if ((team == TFTeam_Red && (red_players > blu_players) || team == TFTeam_Blue && (blu_players > red_players))) {
        team = Team_EnemyTeam(team); // Start filling up the opposing team instead.
      }

    }

  }

}

// Continuously update the state of the control point.
public Action:Timer_UpdatePointOwner(Handle:timer) {

  Respawn_UpdateCapOwner();

}

// Continuously update the state of spawn bases.
public Action:Timer_UpdateSpawnBases(Handle:timer) {

  SpawnBase_UpdateAllBases();

}

// If an Arena: Respawn match has gone on for a long time without a kill, and the point is locked, unlock it.
public Action:Timer_FailsafePointUnlock(Handle:timer) {

  failsafe_timer = INVALID_HANDLE;

  Team_PlayVO(TFTeam_Unassigned, "Announcer.AM_CapEnabled0%d", GetRandomInt(1,4));
  CapArea_Unlock(CapArea_FindByIndex(0));

  // Make the next cap the winner.
  new TFTeam:owner = Objective_GetPointOwner(0);
  SetEntProp(cap_master, Prop_Data, "m_iInvalidCapWinner", _:owner);

}

// Sets an entity's parent attachment.
public Action:Timer_SetAttachment(Handle:timer, DataPack:data) {

  new entity = data.ReadCell();
  decl String:attachment[32];
  data.ReadString(attachment, sizeof(attachment));

  if (IsValidEntity(entity)) {
    SetVariantString(attachment);
    AcceptEntityInput(entity, "SetParentAttachment");
  }

  CloseHandle(data);

}

// "Disables" CTF overtime without resorting to Stripper: Source.
public Action Timer_CheckOvertime(Handle:timer) {

  Respawn_CheckOvertime();


}

// Draws the editor grid.
public Action Timer_DrawEditorGrid(Handle:timer) {

  for (int i = 1; i <= MaxClients; i++) {
    if (IsValidClient(i) && edit_mode[i]) {
      Editor_DrawGrid(i);
    }
  }

}
