/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Action Event_PlayerSpawnPre(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iClient = GetClientOfUserId(GetEventInt(hEvent, "userid"));
	if (IsValidClient(iClient) && IsPlayerAlive(iClient))
	{
		if (!IsFakeClient(iClient))
		{
			if (TF2_GetPlayerClass(iClient) == TFClass_Unknown)
			{
				TF2_SetPlayerClass(iClient, TFClass_Scout);
			}
		}
		
		else
		{
			g_iBotsTanksSpawned++;
		}
	}
}

public Action Event_PlayerSpawnPost(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iClient = GetClientOfUserId(GetEventInt(hEvent, "userid"));
	if (IsValidClient(iClient) && IsPlayerAlive(iClient))
	{
		if (IsFakeClient(iClient))
		{
			// SetEntProp(iClient, Prop_Send, "m_lifeState", 2);
			// new entflags = GetEntityFlags(iClient);
			// SetEntityFlags(iClient, entflags | FL_CLIENT);
			// ChangeClientTeam(iClient, _:TFTeam_Red);
			// SetEntityFlags(iClient, entflags);
			// SetEntProp(iClient, Prop_Send, "m_lifeState", 0);
			
			int i = g_iPointsCaptured;
			while (i >= 0 && i <= MAX_SPAWNS)
			{
				if (i > -1)
				{
					if (g_flSpawns[i][0] != 0.0 || g_flSpawns[i][1] != 0.0 || g_flSpawns[i][2] != 0.0)
					{
						TeleportEntity(iClient, g_flSpawns[i], NULL_VECTOR, NULL_VECTOR);
						TF2_AddCondition(iClient, TFCond_Ubercharged, 5.0);
						
						PrintToServer("%s Teleporting bot (%N) to point %i spawn room..", LOG_TAG, iClient, i);
						break;
					}
				}
				
				i--;
			}
			
			g_flSpawnTime[iClient] = GetEngineTime();
		}
		
		else
		{
			CreateTimer(2.0, AOT_SetClientMovable, iClient, TIMER_FLAG_NO_MAPCHANGE);
			if (g_bJustConnected[iClient])
			{
				CreateTimer(2.0, AOT_ShowConnectMessage, iClient, TIMER_FLAG_NO_MAPCHANGE);
				g_bJustConnected[iClient] = false;
			}
			
			if (!g_bSuicide[iClient])
			{
				if (g_bIsArena())
				{
					TF2_AddCondition(iClient, TFCond_CritRuneTemp, 4.0);
					TF2_AddCondition(iClient, TFCond_Ubercharged, 6.0);
					TF2_AddCondition(iClient, TFCond_SpeedBuffAlly, 8.0);
				}
			}
			
			else
			{
				g_bSuicide[iClient] = false;
			}
		}
		
		// else
		// {
		// 	SetEntProp(iClient, Prop_Send, "m_lifeState", 2);
		// 	new entflags = GetEntityFlags(iClient);
		// 	SetEntityFlags(iClient, entflags | FL_FAKECLIENT);
		// 	ChangeClientTeam(iClient, _:TFTeam_Blue);
		// 	SetEntityFlags(iClient, entflags);
		// 	SetEntProp(iClient, Prop_Send, "m_lifeState", 0);
		// }
	}
}

public Action Event_PlayerDeath(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iDeathFlags = GetEventInt(hEvent, "death_flags");
	if (iDeathFlags & 32)
		return Plugin_Continue;
		
	int iAttacker = GetClientOfUserId(GetEventInt(hEvent, "attacker"));
	int iVictim = GetClientOfUserId(GetEventInt(hEvent, "userid"));
	
	if (IsValidClient(iAttacker) && IsValidClient(iVictim))
	{
		if (iAttacker != iVictim)
		{
			// if (g_bIsKOTH())
			// {
			// 	if (g_iKOTHBluTimeleft + 1 <= AOT_KOTHCalculateTime())
			// 		if (iVictim != iAttacker && IsValidClient(iVictim) && IsValidClient(iAttacker) && GetClientTeam(iVictim) == TEAM_ROBOTS && GetClientTeam(iAttacker) == TEAM_HUMANS && g_iKOTHPointOwner == TEAM_ROBOTS)
			// 			g_iKOTHBluTimeleft += 1;
						
			// 	if (g_iKOTHRedTimeleft + 10 <= AOT_KOTHCalculateTime())
			// 		if (iVictim != iAttacker && IsValidClient(iVictim) && IsValidClient(iAttacker) && GetClientTeam(iVictim) == TEAM_HUMANS && GetClientTeam(iAttacker) == TEAM_ROBOTS && g_iKOTHPointOwner == TEAM_HUMANS)
			// 			g_iKOTHRedTimeleft += 10;
			// }
			
			if (IsFakeClient(iVictim))
			{
				g_flSpawnTime[iVictim] = -1.0;
				if (GetRandomInt(1, 100) <= 5)
					AOT_CreateSupplyDrop(iVictim);
			}
			
			else
			{
				if (g_bIsArena())
				{
					g_iArenaRespawnsLeft--;
					if (g_iArenaRespawnsLeft < 1)
					{
						g_iArenaRespawnsLeft = 0;
						if (GetAlivePlayerCount() > 0)
						{
							if (TF2_GetPlayerClass(iVictim) == TFClass_Scout)
							{
								TF2_SetPlayerClass(iVictim, TFClass_Unknown);
							}
						}
					}
					
					else
					{
						char sFormat[32];
						Format(sFormat, sizeof(sFormat), "%i lives left", g_iArenaRespawnsLeft);
						ShowGameMessage(sFormat, "ico_notify_flag_moving_alt", 1.0);
					}
				}
				
				g_bSuicide[iVictim] = false;
			}
		}
		
		else if (iAttacker == iVictim)
		{
			if (!IsFakeClient(iVictim))
				g_bSuicide[iVictim] = true;
		}
	}
	
	return Plugin_Continue;
}

public Action Event_PlayerClass(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iClient = GetClientOfUserId(GetEventInt(hEvent, "userid"));
	if (IsValidClient(iClient) && !IsFakeClient(iClient))
	{
		Client_RefundUpgrades(iClient);
	}
	
	return Plugin_Continue;
}

public Action Event_CarrierKilled(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	if (GetRandomInt(1, 10) == 1)
	{
		int iRandPlayer = GetRandomAlivePlayer();
		if (IsValidClient(iRandPlayer))
		{
			switch (TF2_GetPlayerClass(iRandPlayer))
			{
				case TFClass_Engineer: 	EmitSoundToAll(SND_CLOSECALL_VO_ENGINEER[GetRandomInt(0, sizeof(SND_CLOSECALL_VO_ENGINEER) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
				case TFClass_Heavy: 	EmitSoundToAll(SND_CLOSECALL_VO_HEAVY[GetRandomInt(0, sizeof(SND_CLOSECALL_VO_HEAVY) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
				case TFClass_Soldier: 	EmitSoundToAll(SND_CLOSECALL_VO_SOLDIER[GetRandomInt(0, sizeof(SND_CLOSECALL_VO_SOLDIER) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
			}
		}
	}
}