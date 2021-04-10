/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2020 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		
**/

/**
 *	==============================================================================================================================================================
 *		
 *		Players
 *		
 *	==============================================================================================================================================================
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
			g_iBotsSpawned++;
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

/**
 *	==============================================================================================================================================================
 *		
 *		Round
 *		
 *	==============================================================================================================================================================
**/

public Action Event_RoundStart(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	if (!g_bMapStarted)
		return Plugin_Continue;
		
	if (g_bMissionComplete)
		return Plugin_Continue;
		
	if (g_bMapStart)
	{
		MvM_RandomMission();
		g_bMapStart = false;
	}
	
	// if (MvM_GetCurrentWave() == 1)
	// {
	// 	MvM_SetCheckpoint(1);
	// }
	
	MvM_ForceInitialize();
	MvM_WipeCredits();
	MvM_RestoreCheckpoint();
	
	AOT_StopWaveMusic();
	
	if (g_bIs5CP() || g_bIsAD() || g_bIsKOTH())
	{
		AOT_SavePointSkins();
		
		GameRules_SetProp("m_nHudType", 2);
		GameRules_SetProp("m_nGameType", 2);
		
		if (g_bIs5CP())
			AOT_5CPResetPoints();
		else if (g_bIsAD())
			AOT_ADResetPoints();
	}
	
	else if (g_bIsPL())
	{
		GameRules_SetProp("m_nHudType", 0);
		GameRules_SetProp("m_nGameType", 0);
		
		if (MvM_GetCurrentWave() > 1 && g_flPayload_Save > -1.0)
			AOT_PLSetPayloadProgress(g_flPayload_Save);
	}
	
	else if (g_bIsArena())
	{
		AOT_ArenaLockPoints();
	}
	
	AOT_UpdateHolograms();
	AOT_ResetRoundVars(true);
	
	AOT_GetSpawnConfig();
	AOT_GetPointConfig();
	AOT_GetStuckConfig();
	
	if (MvM_GetCurrentWave() == 1)
	{
		for (int i = 1; i < MaxClients; i++)
		{
			if (IsValidClient(i) && !IsFakeClient(i))
				Client_RefundUpgrades(i);
		}
		
		if (AOT_GetCapturedCPCount(TEAM_ROBOTS) == 0)
			g_iCurrentStage = 1;
	}
	
	if (g_iCurrentStage > 1)
	{
		PrintToServer("%s Current Stage: %i/%i", LOG_TAG, g_iCurrentStage, g_iTotalStages);
		
		int iSpawn = -1;
		while ((iSpawn = FindEntityByClassname(iSpawn, "info_player_teamspawn")) != -1)
		{
			if (GetEntProp(iSpawn, Prop_Send, "m_iTeamNum") == TEAM_ROBOTS)
			{
				PrintToServer("%s Enabling team %i spawn for stage %i (%i)..", LOG_TAG, GetEntProp(iSpawn, Prop_Send, "m_iTeamNum"), g_iCurrentStage, iSpawn);
				AcceptEntityInput(iSpawn, "Enable");
			}
		}
	}
	
	char sSearch[32];
	if (g_bIsArena())
		Format(sSearch, sizeof(sSearch), "team_control_point");
	else
		Format(sSearch, sizeof(sSearch), "func_regenerate");
		
	int iLockers = -1;
	while ((iLockers = FindEntityByClassname(iLockers, sSearch)) != -1)
	{
 		float flPosition[3];
		GetEntPropVector(iLockers, Prop_Send, "m_vecOrigin", flPosition);
		
		float flMin[3], flMax[3];
		GetEntPropVector(iLockers, Prop_Send, "m_vecMins", flMin);
		GetEntPropVector(iLockers, Prop_Send, "m_vecMaxs", flMax);
		
 		// AcceptEntityInput(iLockers, "Kill");
		int iUpgradeStation = CreateEntityByName("func_upgradestation");
		if (IsValidEdict(iUpgradeStation))
		{
			DispatchKeyValue(iUpgradeStation, "model", MDL_EMPTY);
			DispatchKeyValueVector(iUpgradeStation, "origin", flPosition);
			DispatchSpawn(iUpgradeStation);
			
			ActivateEntity(iUpgradeStation);
			AcceptEntityInput(iUpgradeStation, "Enable");
			
			TeleportEntity(iUpgradeStation, flPosition, NULL_VECTOR, NULL_VECTOR);
			
			SetEntPropVector(iUpgradeStation, Prop_Send, "m_vecMins", flMin);
			SetEntPropVector(iUpgradeStation, Prop_Send, "m_vecMaxs", flMax);
			
			SDKHook(iLockers, SDKHook_StartTouch, Hook_StartUpgrade);
	 		SDKHook(iLockers, SDKHook_EndTouch, Hook_EndUpgrade);
			 
			SDKHook(iUpgradeStation, SDKHook_StartTouch, Hook_StartUpgrade);
	 		SDKHook(iUpgradeStation, SDKHook_EndTouch, Hook_EndUpgrade);
		}
		
		else
			LogError("Could not create func_upgradestation.");
	}
	
	int iProp = -1;
	char sModel[PLATFORM_MAX_PATH];
	
	while ((iProp = FindEntityByClassname(iProp, "prop_dynamic")) != -1)
	{
		GetEntPropString(iProp, Prop_Data, "m_ModelName", sModel, sizeof(sModel));
		if (StrContains(sModel, "resupply_locker") != -1 || StrContains(sModel, "medieval_resupply") != -1)
		{
			// SetEntityModel(iProp, MDL_UPGRADESTATION);
			
			int iOutline = CreateEntityByName("tf_taunt_prop");
			SetEntityModel(iOutline, sModel);
			
			SetEntPropEnt(iProp, Prop_Data, "m_hEffectEntity", iOutline);
			SetEntProp(iOutline, Prop_Send, "m_bGlowEnabled", 1);
			
			int iFlags = GetEntProp(iOutline, Prop_Send, "m_fEffects");
			SetEntProp(iOutline, Prop_Send, "m_fEffects", iFlags|(1 << 0)|16|8);
			
			SetVariantString("!activator");
			AcceptEntityInput(iOutline, "SetParent", iProp);
			
			SDKHook(iOutline, SDKHook_SetTransmit, Hook_ResupplyOutlineTransmit);
		}
		
		if (g_bIsArena())
		{
			if (StrContains(sModel, "cap_point_base"))
			{
				AcceptEntityInput(iProp, "Kill");
			}
		}
	}
	
	if (g_bIsArena())
	{
		int iCaptureArea = -1;
		while ((iCaptureArea = FindEntityByClassname(iCaptureArea, "trigger_capture_area")) != -1)
		{
			AcceptEntityInput(iCaptureArea, "Kill");
		}
	}
	
	int iParent = -1;
	int iRedFlag = -1;
	
	if (g_bIsPL())
	{
		while ((iParent = FindEntityByClassname(iParent, "func_tracktrain")) != -1)
		{
			break;
		}
	}
	
	else if (g_bIsKOTH() || g_bIsArena())
	{
		while ((iParent = FindEntityByClassname(iParent, "team_control_point")) != -1)
		{
			break;
		}
	}
	
	else if (g_bIs5CP())
	{
		if (IsValidEntity(g_iCPCapping))
			iParent = g_iCPCapping;
		else if (IsValidEntity(g_iCPCapped))
			iParent = g_iCPCapped;
		else
			iParent = AOT_GetNextCP();
	}
	
	else if (g_bIsAD())
	{
		iParent = AOT_GetNextCP();
	}
	
	else if (g_bIsCTF())
	{
		while ((iRedFlag = FindEntityByClassname(iRedFlag, "item_teamflag")) != -1)
		{
			if (GetEntProp(iRedFlag, Prop_Send, "m_iTeamNum") == TEAM_HUMANS)
			{
				PrintToServer("%s Found red intel.", LOG_TAG);
				
				char sMapName[128];
				GetCurrentMap(sMapName, sizeof(sMapName));
				
				// the intel is inside the wall
				if (StrEqual(sMapName, "ctf_sawmill"))
				{
					g_vCTFRedFlagPos[0] = -288.864501;
					g_vCTFRedFlagPos[1] = 1661.989257;
					g_vCTFRedFlagPos[2] = -335.968750;
				}
				
				else
					GetEntPropVector(iRedFlag, Prop_Send, "m_vecOrigin", g_vCTFBlueFlagPos);
					
				break;
			}
		}
		
		while ((iParent = FindEntityByClassname(iParent, "item_teamflag")) != -1)
		{
			if (GetEntProp(iParent, Prop_Send, "m_iTeamNum") == TEAM_ROBOTS)
			{
				PrintToServer("%s Found blue intel.", LOG_TAG);
				GetEntPropVector(iParent, Prop_Send, "m_vecOrigin", g_vCTFRedFlagPos);
				break;
			}
		}
	}
	
	else if (g_bIsPD())
	{
		while ((iParent = FindEntityByClassname(iParent, "func_capturezone")) != -1)
		{
			break;
		}
	}
	
	if (iParent > 0)
	{
		float flPos[3];
		GetEntPropVector(iParent, Prop_Send, "m_vecOrigin", flPos);
		
		if (g_bIsCTF())
		{
			int iExistingFlag = -1;
			while ((iExistingFlag = FindEntityByClassname(iExistingFlag, "item_teamflag")) != -1)
			{
				AcceptEntityInput(iExistingFlag, "Kill");
			}
			
			int iExistingCaptureZone = -1;
			while ((iExistingCaptureZone = FindEntityByClassname(iExistingCaptureZone, "func_capturezone")) != -1)
			{
				AcceptEntityInput(iExistingCaptureZone, "Kill");
			}
		}
		
		g_iFlag = CreateEntityByName("item_teamflag");
		if (IsValidEdict(g_iFlag))
		{
			DispatchKeyValue(g_iFlag, "targetname", "mvm_bomb");
			SetVariantInt(3);
			AcceptEntityInput(g_iFlag, "SetTeam");
			// DispatchKeyValue(g_iFlag, "StartDisabled", "1");
			DispatchKeyValue(g_iFlag, "GameType", "1");
			
			if (g_bIsDecoyBombMode())
			{
				DispatchKeyValue(g_iFlag, "flag_model", MDL_BOMB_PL);
				DispatchKeyValue(g_iFlag, "trail_effect", "0");
			}
			else
				DispatchKeyValue(g_iFlag, "flag_model", MDL_BOMB);
				
			DispatchKeyValueVector(g_iFlag, "origin", flPos);
			DispatchSpawn(g_iFlag);
			ActivateEntity(g_iFlag);
			
			if (g_bIsCTF())
			{
				SetVariantInt(AOT_CTFCalculateResetTime());
				PrintToServer("%s Set the flag return time to %is", LOG_TAG, AOT_CTFCalculateResetTime());
			}
			
			else
				SetVariantInt(999999999);
				
			AcceptEntityInput(g_iFlag, "SetReturnTime");
			AcceptEntityInput(g_iFlag, "Enable");
			
			SDKHook(g_iFlag, SDKHook_Touch, Hook_BombTouch);
			SDKHook(g_iFlag, SDKHook_StartTouch, Hook_BombTouch);
			// TeleportEntity(g_iFlag, flPos, NULL_VECTOR, NULL_VECTOR);
			
			if (!g_bIsCTF())
			{
				// SetVariantString("!activator");
				// AcceptEntityInput(g_iFlag, "SetParent", iParent);
			}
			
			if (g_bIsDecoyBombMode())
			{
				SDKHook(g_iFlag, SDKHook_SetTransmit, Hook_BombTransmit);
			}
			
			PrintToServer("%s Spawned bomb (%i) and parented (%i)", LOG_TAG, g_iFlag, iParent);
			
		}
		
		else
		{
			LogError("Could not create item_teamflag.");
		}
			
		if (!g_bIsCTF())
			AOT_CreateCaptureZone(iParent, flPos);
		else
			AOT_CreateCaptureZone();
	}
	
	ShowGameMessage("Tip: Remember to refund your upgrades if you lose all of your credits", "obj_status_icon_wrench", 5.0);
	return Plugin_Continue;
}

public Action Event_RoundEnd(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	if (g_bIsKOTH())
		AOT_KOTHResetPoint();
		
	else if (g_bIsCTF())
		g_iZone = -1;
		
	if (g_iTotalStages > 1)
	{
		g_iCurrentStage++;
		if (g_iCurrentStage > g_iTotalStages)
		{
			MvM_JumpToWave(1);
			ShowGameMessage("The robots have taken over all map stages. The mission has reset to the start!", "cappoint_progressbar_blocked", 5.0);
			g_iCurrentStage = 1;
		}
	}
	
	AOT_StopWaveMusic();
	AOT_ResetCPIconPositions();
	AOT_ResetRoundVars(true);
	
	// g_bBetweenWaves = true;
	return Plugin_Continue;
}

public Action Event_WaveStart(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	// if (MvM_GetCurrentWave() == 1)
	// {
	AOT_ResetRoundVars();
	CreateTimer(5.0, Timer_StripperFailCheck, _, TIMER_FLAG_NO_MAPCHANGE);
	// }
	
	int iObjectiveResource = TF2_GetObjectiveResource();
	if (iObjectiveResource > MaxClients)
	{
		if (g_bIs5CP())
		{
			if (AOT_GetTotalCPCount() == 3)
				SetEntPropFloat(iObjectiveResource, Prop_Send, "m_flCustomPositionX", 0.33);
			else
				SetEntPropFloat(iObjectiveResource, Prop_Send, "m_flCustomPositionX", 0.25);
		}
		else if (g_bIsAD())
			SetEntPropFloat(iObjectiveResource, Prop_Send, "m_flCustomPositionX", 0.33);
		else if (g_bIsKOTH())
			SetEntPropFloat(iObjectiveResource, Prop_Send, "m_flCustomPositionX", 0.40);
		else if (g_bIsArena())
			SetEntPropFloat(iObjectiveResource, Prop_Send, "m_flCustomPositionX", 2.0);
	}
	
	if (g_iTotalStages > 1)
	{
		if (g_iCurrentStage == g_iTotalStages)
		{
			CPrintToChatAll("{red}WARNING: The mission will reset to the first wave if the enemy captures this stage!");
			PrintCenterTextAll("WARNING: The mission will reset to the first wave if the enemy captures this stage!");
		}
		
		else if (g_iCurrentStage == g_iTotalStages - 1)
		{
			CPrintToChatAll("{red}WARNING: The mission will reset to the first wave if the enemy captures the last 2 stages!");
			PrintCenterTextAll("WARNING: The mission will reset to the first wave if the enemy captures the last 2 stages!");
		}
		
		else
		{
			CPrintToChatAll("{red}WARNING: The mission will reset to the first wave if the enemy captures all %i stages!", g_iTotalStages);
			PrintCenterTextAll("WARNING: The mission will reset to the first wave if the enemy captures all %i stages!", g_iTotalStages);
		}
	}
	
	DataPack hDatapack;
	if (g_bIsCTF())
	{
		g_bCTFDroppedBomb = false;
		g_iCTFCarrier = -1;
		
		AOT_CreateCaptureZone();
		ShowGameMessage("Stop the bomb from getting deployed!", "ico_demolish", 5.0);
		
		hDatapack = new DataPack();
		WritePackFloat(hDatapack, 5.0);
		WritePackString(hDatapack, "ico_notify_highfive");
		WritePackString(hDatapack, "Robots are on the way to your base to retrieve the bomb");
		CreateTimer(6.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackFloat(hDatapack, 5.0);
		WritePackString(hDatapack, "ico_notify_flag_home_alt");
		WritePackString(hDatapack, "The bomb will reset every wave");
		CreateTimer(11.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
	}
	
	else if (g_bIsPL())
	{
		ShowGameMessage("Stop the payload from reaching the bomb pit!", "ico_kart", 5.0);
		
		// hDatapack = new DataPack();
		// WritePackFloat(hDatapack, 5.0);
		// WritePackString(hDatapack, "ico_notify_flag_home_alt");
		// WritePackString(hDatapack, "The payload will roll back to the last checkpoint every wave");
		// CreateTimer(6.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		float flSave = AOT_PLGetCurrentProgress();
		if (flSave > -1.0)
			g_flPayload_Save = flSave;
	}
	
	else if (g_bIsKOTH())
	{
		hDatapack = new DataPack();
		WritePackFloat(hDatapack, 5.0);
		WritePackString(hDatapack, "ico_notify_ten_seconds");
		WritePackString(hDatapack, "Control point unlocks in 10 seconds");
		CreateTimer(20.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		CreateTimer(30.0, Timer_KOTHUnlockPoints, _, TIMER_FLAG_NO_MAPCHANGE);
		ShowGameMessage("Control point will unlock in 30 seconds", "ico_notify_thirty_seconds", 5.0);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_1S);
		CreateTimer(29.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_2S);
		CreateTimer(28.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_3S);
		CreateTimer(27.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_4S);
		CreateTimer(26.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_5S);
		CreateTimer(25.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_10S);
		CreateTimer(20.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_20S);
		CreateTimer(10.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_30S);
		CreateTimer(0.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		g_flKOTHRoundStartTime = GetEngineTime();
		
		AOT_RestoreKOTHTimer();
		AOT_KOTHHideTimer();
		
		int iCP = AOT_GetCenterCP();
		if (IsValidEntity(iCP))
		{
			SetVariantInt(1);
			AcceptEntityInput(iCP, "SetLocked");
		}
	}
	
	else if (g_bIs5CP())
	{
		// if (AOT_GetTotalCPCount() == 5)
		// {
		hDatapack = new DataPack();
		WritePackFloat(hDatapack, 5.0);
		WritePackString(hDatapack, "ico_notify_ten_seconds");
		WritePackString(hDatapack, "Control point unlocks in 10 seconds");
		CreateTimer(50.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackFloat(hDatapack, 5.0);
		WritePackString(hDatapack, "ico_notify_thirty_seconds");
		WritePackString(hDatapack, "Control point unlocks in 30 seconds");
		CreateTimer(30.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		CreateTimer(60.0, Timer_5CPUnlockPoints, _, TIMER_FLAG_NO_MAPCHANGE);
		ShowGameMessage("Control point will unlock in 60 seconds", "ico_notify_sixty_seconds", 5.0);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_1S);
		CreateTimer(59.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_2S);
		CreateTimer(58.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_3S);
		CreateTimer(57.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_4S);
		CreateTimer(56.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_5S);
		CreateTimer(55.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_10S);
		CreateTimer(50.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_20S);
		CreateTimer(40.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_30S);
		CreateTimer(30.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackString(hDatapack, SND_COUNTDOWN_BEGIN_60S);
		CreateTimer(0.0, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		g_fl5CPRoundStartTime = GetEngineTime();
		// }
		
		int iCP = -1;
		while ((iCP = FindEntityByClassname(iCP, "team_control_point_master")) != -1)
		{
			SetEntProp(iCP, Prop_Data, "m_flUnlockTime", 0);
		}
	}
	
	else if (g_bIsAD())
	{
		ShowGameMessage("Defend your control points from the robots", "cappoint_progressbar_blocked", 5.0);
		
		hDatapack = new DataPack();
		WritePackFloat(hDatapack, 5.0);
		WritePackString(hDatapack, "ico_notify_flag_home_alt");
		WritePackString(hDatapack, "All control points will reset every wave");
		CreateTimer(6.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
	}
	
	else if (g_bIsArena())
	{
		ShowGameMessage("Survive from the robot attack!", "d_purgatory", 5.0);
		
		hDatapack = new DataPack();
		WritePackFloat(hDatapack, 5.0);
		WritePackString(hDatapack, "ico_ghost");
		
		char sFormat[64];
		Format(sFormat, sizeof(sFormat), "Your team has a shared total of %i lives per wave", ARENA_MAX_LIVES);
		WritePackString(hDatapack, sFormat);
		CreateTimer(6.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackFloat(hDatapack, 5.0);
		WritePackString(hDatapack, "ico_notify_sixty_seconds");
		WritePackString(hDatapack, "You will take significantly longer to respawn after team lives run out");
		CreateTimer(11.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackFloat(hDatapack, 5.0);
		WritePackString(hDatapack, "obj_status_icon_sapper");
		WritePackString(hDatapack, "You can pay credits to respawn instantly after team lives run out");
		CreateTimer(16.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackFloat(hDatapack, 5.0);
		WritePackString(hDatapack, "leaderboard_streak");
		WritePackString(hDatapack, "Medics can revive teammates infinitely");
		CreateTimer(21.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		
		hDatapack = new DataPack();
		WritePackFloat(hDatapack, 5.0);
		WritePackString(hDatapack, "obj_status_icon_wrench");
		WritePackString(hDatapack, "Upgrade near a dispenser during a wave by calling for medic");
		CreateTimer(26.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
	}
	
	AOT_StopWaveMusic();
	AOT_StartWaveMusic();
	
	if (GetRandomInt(1, 10) == 10)
		EmitSoundToAll(SND_SIREN);
		
	// g_bBetweenWaves = false;
	g_bMissionComplete = false;
	g_bTruce = false;
	
	return Plugin_Continue;
}

public Action Event_WaveEnd(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	if (g_bIsKOTH())
	{
		AOT_KOTHResetPoint();
		// AOT_KOTHSaveTimer();
	}
	
	else if (g_bIs5CP())
		AOT_5CPResetPoints();
		
	else if (g_bIsAD())
		AOT_ADResetPoints();
		
	else if (g_bIsPL())
		AOT_PLRollBack();
		
	AOT_StopWaveMusic();
	AOT_ResetCPIconPositions();
	AOT_ResetRoundVars();
	// g_bBetweenWaves = true;
	
	int iRandPlayer = GetRandomAlivePlayer();
	if (IsValidClient(iRandPlayer))
	{
		if (GetRandomInt(1, 2) == 1)
		{
			switch (TF2_GetPlayerClass(iRandPlayer))
			{
				case TFClass_Engineer: 	EmitSoundToAll(SND_ENCOURAGEUPGRADE_VO_ENGINEER[GetRandomInt(0, sizeof(SND_ENCOURAGEUPGRADE_VO_ENGINEER) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
				case TFClass_Heavy: 	EmitSoundToAll(SND_ENCOURAGEUPGRADE_VO_HEAVY[GetRandomInt(0, sizeof(SND_ENCOURAGEUPGRADE_VO_HEAVY) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
				case TFClass_Medic: 	EmitSoundToAll(SND_ENCOURAGEUPGRADE_VO_MEDIC[GetRandomInt(0, sizeof(SND_ENCOURAGEUPGRADE_VO_MEDIC) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
				case TFClass_Soldier: 	EmitSoundToAll(SND_ENCOURAGEUPGRADE_VO_SOLDIER[GetRandomInt(0, sizeof(SND_ENCOURAGEUPGRADE_VO_SOLDIER) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
			}
		}
		
		else
		{
			switch (TF2_GetPlayerClass(iRandPlayer))
			{
				case TFClass_Engineer: 	EmitSoundToAll(SND_WAVEEND_VO_ENGINEER[GetRandomInt(0, sizeof(SND_WAVEEND_VO_ENGINEER) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
				case TFClass_Heavy: 	EmitSoundToAll(SND_WAVEEND_VO_HEAVY[GetRandomInt(0, sizeof(SND_WAVEEND_VO_HEAVY) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
				case TFClass_Medic: 	EmitSoundToAll(SND_WAVEEND_VO_MEDIC[GetRandomInt(0, sizeof(SND_WAVEEND_VO_MEDIC) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
				case TFClass_Soldier: 	EmitSoundToAll(SND_WAVEEND_VO_SOLDIER[GetRandomInt(0, sizeof(SND_WAVEEND_VO_SOLDIER) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
			}
		}
	}
	
	if (g_bIsPL())
	{
		// CreateTimer(1.0, MvM_ResetMap, _, TIMER_FLAG_NO_MAPCHANGE);
	}
	
	ShowGameMessage("Tip: Upgrade remotely by caling MEDIC [%voicemenu 0 0%] near a dispenser between waves", "obj_status_icon_wrench", 5.0);
	return Plugin_Continue;
}

public Action Event_MissionComplete(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	AOT_StopWaveMusic();
	EmitSoundToAll(SND_VICTORY);
	
	g_bMissionComplete = true;
	CreateTimer(20.0, Timer_MissionComplete, _, TIMER_FLAG_NO_MAPCHANGE);
	
	PrintCenterTextAll("The map will change in 20 seconds");
}

public Action Timer_MissionComplete(Handle hTimer)
{
	char sMap[256];
	GetNextMap(sMap, sizeof(sMap));
	
	if (IsMapValid(sMap))
		ServerCommand("changelevel %s", sMap);
		
	else
	{
		GetCurrentMap(sMap, sizeof(sMap));
		ServerCommand("changelevel %s", sMap);
	}
}

/**
 *	==============================================================================================================================================================
 *		
 *		Objectives
 *		
 *	==============================================================================================================================================================
**/

public Action Event_Flag(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	if (GameRules_GetRoundState() == RoundState_RoundRunning)
	{
		int iClient = GetEventInt(hEvent, "player");
		if (GetEventInt(hEvent, "eventtype") == TF_FLAGEVENT_PICKEDUP)
		{
			// other methods to drop the flag
			// SDKHooks_TakeDamage(iClient, iClient, iClient, 999999999);
			// ForcePlayerSuicide(iClient);
			// AcceptEntityInput(g_iFlag, "ForceDrop");
			
			if (g_bIsCTF())
			{
				if (!g_bCTFDroppedBomb)
				{
					g_bCTFDroppedBomb = true;
					FakeClientCommand(iClient, "dropitem");
					
					// teleport the bomb to the blue intel base
					TeleportEntity(g_iFlag, g_vCTFBlueFlagPos, NULL_VECTOR, NULL_VECTOR);
				}
				
				else
				{
					g_iCTFCarrier = GetEventInt(hEvent, "player");
					g_flCTFLastDroppedTime = -1.0;
					
					if (GetEngineTime() - g_flCTFLastBombWarning >= CTF_BOMB_WARNING_INTERVAL)
					{
						EmitSoundToAll(SND_BOMB_PICKUP);
						EmitSoundToAll(SND_BOMB_PICKUP_VO[GetRandomInt(0, sizeof(SND_BOMB_PICKUP_VO) - 1)]);
						
						g_flCTFLastBombWarning = GetEngineTime();
					}
				}
			}
			
			else if (g_bIsDecoyBombMode())
			{
				FakeClientCommand(iClient, "dropitem");
			}
		}
		
		else if (GetEventInt(hEvent, "eventtype") == TF_FLAGEVENT_DROPPED)
		{
			g_iCTFCarrier = -1;
			g_flCTFLastDroppedTime = GetEngineTime();
		}
	}
}

public Action Event_FlagCaptured(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	// int iTeam = GetEventInt(hEvent, "capping_team");
	if (g_bIsCTF())
	{
		MvM_ForceWaveRestart(TEAM_ROBOTS);
	}
}

public Action Event_PointCaptured(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iTeam = GetEventInt(hEvent, "team");
	if (g_bIsKOTH())
	{
		g_iKOTHPointOwner = iTeam;
		g_bKOTHCapping = false;
	}
	
	else if (g_bIs5CP())
	{
		if (AOT_GetCapturedCPCount(TEAM_HUMANS) == AOT_GetTotalCPCount())
		{
			AOT_5CPResetPoints();
			if (MvM_GetCurrentWave() == MvM_GetTotalWaves())
			{
				MvM_ForceVictory();
			}
			
			else
			{
				MvM_GiveBonusCredits();
				MvM_ForceWaveEnd(true);
			}
		}
		
		else if (AOT_GetCapturedCPCount(TEAM_ROBOTS) == AOT_GetTotalCPCount())
		{
			MvM_ForceWaveRestart(TEAM_ROBOTS);
		}
		
		else
		{
			if (iTeam == TEAM_HUMANS)
				g_iCPCapped = AOT_FindCPByIndex(GetEventInt(hEvent, "cp"));
			else
				g_iCPCapped = -1;
		}
		
		if (iTeam == TEAM_HUMANS)
		{
			if (g_iPointsCaptured - 1 > -1)
				g_iPointsCaptured--;
		}
		
		else
			g_iPointsCaptured++;
	}
	
	else if (g_bIsAD())
	{
		if (iTeam == TEAM_ROBOTS)
		{
			if (AOT_GetCapturedCPCount(TEAM_ROBOTS) < AOT_GetTotalCPCount())
			{
				g_iPointsCaptured++;
				AOT_StunRobots(AD_STUN_TIME);
			}
		}
		
		g_bADCapping = false;
	}
	
	else if (g_bIsPL())
	{
		if (iTeam == TEAM_ROBOTS)
		{
			AOT_UpdateHolograms();
			g_iPointsCaptured++;
			
			float flCheckpoint = AOT_PLGetCurrentProgress();
			if (flCheckpoint > -1.0)
				g_flPayload_Checkpoint = flCheckpoint;
		}
		
		// else if (iTeam == TEAM_HUMANS)
		// {
		// 	if (MvM_GetCurrentWave() == MvM_GetTotalWaves())
		// 	{
		// 		MvM_ForceVictory();
		// 	}
			
		// 	else
		// 	{
		// 		MvM_ForceWaveRestart(TEAM_HUMANS);
		// 		MvM_JumpToWave(MvM_GetCurrentWave() + 1);
		// 	}
		// }
	}
}

public Action Event_PointStartCapture(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iCP = AOT_FindCPByIndex(GetEventInt(hEvent, "cp"));
	int iTeam = GetEventInt(hEvent, "capteam");
	
	if (iTeam == TEAM_HUMANS)
	{
		int iCPTeam = GetEntProp(iCP, Prop_Data, "m_iTeamNum");
		if (iCPTeam != TEAM_HUMANS)
		{
			if (g_bIs5CP())
			{
				PrintToServer("%s Point (%i) needs to be defended.", LOG_TAG, iCP);
				g_iCPCapping = iCP;
			}
			
			else if (g_bIsKOTH())
			{
				PrintToServer("%s KOTH control point (%i) needs to be defended.", LOG_TAG, iCP);
				g_bKOTHHumansCapping = true;
			}
		}
	}
	
	else if (g_bIsAD())
	{
		PrintToServer("%s Point (%i) needs to be defended.", LOG_TAG, iCP);
		g_bADCapping = true;
	}
	
	if (g_bIsKOTH())
	{
		PrintToServer("%s Point (%i) needs to be defended.", LOG_TAG, iCP);
		g_bKOTHCapping = true;
	}
}

public Action Event_PointCaptureBroken(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iCP = AOT_FindCPByIndex(GetEventInt(hEvent, "cp"));
	Event_EndCapture(iCP);
	
	if (g_bIsKOTH())
	{
		g_bKOTHCapping = false;
	}
}

public Action Event_PointCaptureBlocked(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iCP = AOT_FindCPByIndex(GetEventInt(hEvent, "cp"));
	Event_EndCapture(iCP);
}

public void Event_EndCapture(int iCP)
{
	if (g_bIs5CP())
	{
		PrintToServer("%s Checking whether point (%i) still needs to be defended (%i)", LOG_TAG, g_iCPCapped, iCP);
		if (iCP == g_iCPCapping)
		{
			g_iCPCapping = -1;
		}
	}
	
	else if (g_bIsKOTH())
	{
		g_bKOTHHumansCapping = false;
	}
	
	else if (g_bIsAD())
	{
		g_bADCapping = false;
	}
}

/**
 *	==============================================================================================================================================================
 *		
 *		Others
 *		
 *	==============================================================================================================================================================
**/

public Action Event_RestartTimer(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iTime = GetEventInt(hEvent, "time");
	if (iTime == 3)
	{
		char sAudio[PLATFORM_MAX_PATH];
		Format(sAudio, sizeof(sAudio), SND_COUNTDOWN[GetRandomInt(0, sizeof(SND_COUNTDOWN)) - 1]);
		
		EmitSoundToAll(sAudio);
		EmitSoundToAll(sAudio);
		EmitSoundToAll(sAudio);
	}
	
	return Plugin_Continue;
}

public void TF2_OnConditionRemoved(int iClient, TFCond iCondition)
{
	if (IsValidClient(iClient) && IsFakeClient(iClient) && IsPlayerAlive(iClient))
	{
		if (iCondition == TFCond_MVMBotRadiowave)
		{
			TF2_AddCondition(iClient, TFCond_CritRuneTemp, 5.0);
		}
	}
}

public int TF2Items_OnGiveNamedItem_Post(int iClient, char[] sClassname, int iIndex, int iLevel, int iQuality, int iEntity)
{
	if (IsFakeClient(iClient))
	{
		char sName[64];
		GetClientName(iClient, sName, sizeof(sName));
		
		if (StrContains(sName, "Super") != -1 && TF2_GetPlayerClass(iClient) == TFClass_Scout)
		{
			PrintToServer("%s %s was given 5X cap rate.", LOG_TAG, sName);
			TF2Attrib_SetByName(iClient, "increase player capture value", 5.0);
		}
	}
}