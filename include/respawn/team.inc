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

#if defined _respawn_include_team
  #endinput
#endif
#define _respawn_include_team

/**
 * Returns the opposite team in TF2 (i.e. RED if the team is BLU and vice-versa).
 *
 * @param team             Team to find the enemy team of.
 * @return                 The enemy team.
 * @error                  If the team is not RED or BLU.
 */
stock TFTeam:Team_EnemyTeam(TFTeam:team) {

  if (_:team < 2 || _:team > 3) {
    ThrowError("Attempted to find the enemy team of team #%d, which is not a team in play.", team);
  }
  return TFTeam:(2 + (_:team + 1) % 2);

}

/**
 * Emits a sound to an entire team.
 * Takes the same parameters as EmitSoundToClient().
 *
 * @param team              Team index.
 * @param sample		        Sound file name relative to the "sounds" folder.
 * @param entity		        Entity to emit from.
 * @param channel		        Channel to emit with.
 * @param level			        Sound level.
 * @param flags	         	  Sound flags.
 * @param volume		        Sound volume.
 * @param pitch			        Sound pitch.
 * @param speakerentity   	Unknown.
 * @param origin		        Sound origin.
 * @param dir			          Sound direction.
 * @param updatePos	        Unknown.
 * @param soundtime      	  Alternate time to play sound for.
 * @noreturn
 */
stock Team_EmitSound(TFTeam:team,
                     const String:sample[],
                     entity = SOUND_FROM_PLAYER,
                     channel = SNDCHAN_AUTO,
                     level = SNDLEVEL_NORMAL,
                     flags = SND_NOFLAGS,
                     Float:volume = SNDVOL_NORMAL,
                     pitch = SNDPITCH_NORMAL,
                     speakerentity = -1,
                     const Float:origin[3] = NULL_VECTOR,
                     const Float:dir[3] = NULL_VECTOR,
                     bool:updatePos = true,
                     Float:soundtime = 0.0) {

  for (new i = 1; i <= MaxClients; i++) {

    if (IsValidClient(i) && TFTeam:GetClientTeam(i) == team) {
      EmitSoundToClient(i, sample, entity, channel, level, flags, volume, pitch,
        speakerentity, origin, dir, updatePos, soundtime);
    }

  }

}

/*
 * Plays a voiceover to the given team via tf_gamerules.
 *
 * @param team             Index of the team to play the voicover to.
 * @param vo_raw           Name of the voiceover rule.
 * @noreturn
 */
stock Team_PlayVO(TFTeam:team, const String:vo_raw[], any:...) {

  // Format the VO name (useful when picking a random VO)
  decl String:vo[255];
  VFormat(vo, sizeof(vo), vo_raw, 3);

  decl String:input[32] = "PlayVO";
  if (team == TFTeam_Red) {
    input = "PlayVORed";
  } else if (team == TFTeam_Blue) {
    input = "PlayVOBlue";
  }

  Log("%s %s", input, vo);

  SetVariantString(vo);
  AcceptEntityInput(gamerules, input);

}

/**
 * Counts the players in a team, alive or dead.
 *
 * @param team             Team index.
 * @return                 Number of players.
 */
stock Team_CountPlayers(TFTeam:team) {

  new count = 0;
  for (new i = 1; i <= MaxClients; i++) {
    if (IsValidClient(i) && TFTeam:GetClientTeam(i) == team) {
      count++;
    }
  }
  return count;

}

/**
 * Counts the number of living players in a team.
 *
 * @param team             Team index.
 * @param dead_client      Client to consider as dead, if any.
 * @return                 Number of living players.
 */
stock Team_CountAlivePlayers(TFTeam:team, dead_client = -1) {

   new count = 0;
   for (new i = 1; i <= MaxClients; i++) {
     if (i != dead_client && IsValidClient(i) && TFTeam:GetClientTeam(i) == team && IsPlayerAlive(i)) {
       count++;
     }
   }
   return count;

 }

/**
 * Respawns the dead members of a team.
 *
 * @param team
 * @param silent
 * @return
 */
stock Team_RespawnWithEffects(TFTeam:team, silent = false) {

  num_revived_players = 0;
  for (new i = 1; i <= MaxClients ; i++) {
    if (IsValidClient(i)) {
      if (!IsPlayerAlive(i) && TFTeam:GetClientTeam(i) == team) {
        Player_RespawnWithEffects(i);
        num_revived_players++;
        #if defined _STATSD
        if (statsd) { StatsD_Count("players_revived.all", num_revived_players); }
        #endif
      }
    }
  }

  if (num_revived_players > 0 && !silent) {
    new TFTeam:enemy_team = Team_EnemyTeam(team);
    Team_EmitSound(TFTeam_Unassigned, SOUND_FRIENDLY_CAP);
    Team_EmitSound(TFTeam_Spectator,  SOUND_FRIENDLY_CAP);
    Team_EmitSound(team,              SOUND_FRIENDLY_CAP);
    Team_EmitSound(enemy_team,        SOUND_ENEMY_CAP);

    roundstat_players_respawned[_:team - 2] += num_revived_players;
    #if defined _STATSD
    if (statsd) {
      if (team == TFTeam_Blue) {
        StatsD_Count("players_revived.blu", num_revived_players);
      } else if (team == TFTeam_Red) {
        StatsD_Count("players_revived.red", num_revived_players);
      }
    }
    #endif
  }

  return num_revived_players;

}
