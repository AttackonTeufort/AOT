/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Action Hook_OverrideSounds(int iClients[64], int &iNumClients, char sSound[PLATFORM_MAX_PATH], int &iEntity, int &iChannel, float &flVolume, int &iLevel, int &iPitch, int &iFlags)
{
	// if (StrContains(sSound, "announcer_begins_3sec.mp3", false) != -1)
	// {
	// 	char sAudio[PLATFORM_MAX_PATH];
	// 	Format(sAudio, sizeof(sAudio), SND_COUNTDOWN[GetRandomInt(0, sizeof(SND_COUNTDOWN) - 1)]);
		
	// 	EmitSoundToAll(sAudio);
	// 	EmitSoundToAll(sAudio);
	// 	EmitSoundToAll(sAudio);
		
	// 	return Plugin_Stop;
	// }
	
	return Plugin_Continue;
}

public Action Hook_VoiceMenu(int iClient, const char[] sCommand, int iArgc)
{
	if (iArgc < 2 || !IsPlayerAlive(iClient))
		return Plugin_Continue;
		
	char sArg[255];
	GetCmdArgString(sArg, sizeof(sArg));
	
	StripQuotes(sArg);
	TrimString(sArg);
	
	if (!StrEqual(sArg, "0 0"))
		return Plugin_Continue;
		
	if (g_bIsArena() && !MvM_IsBetweenWaves() && !Client_IsNearDispenser(iClient))
		return Plugin_Continue;
		
	if (!g_bIsArena() && !Client_IsNearDispenser(iClient))
		return Plugin_Continue;
		
	if (!g_bIsArena() && !MvM_IsBetweenWaves())
		return Plugin_Continue;
		
	Client_SetUpgrading(iClient, true);
	g_bUpgrading[iClient] = true;
	
	return Plugin_Continue;
}

// public Action AOT_DoorClosing(const char[] sOutput, int iCaller, int iActivator, float flDelay)
// {
// 	AcceptEntityInput(iCaller, "Open");
// }

public Action Hook_KothLogicSpawn(int iEntity)
{
	if (g_bIsKOTH())
	{
		DispatchKeyValue(iEntity, "timer_length", "671");
		DispatchKeyValue(iEntity, "unlock_point", "0");
	}
}

public Action Hook_ArenaLogicSpawn(int iEntity)
{
	if (g_bIsArena())
	{
		DispatchKeyValue(iEntity, "unlock_point", "0");
	}
}

public Action Hook_EnterSpawn(int iSpawn, int iEntity)
{
	if (iEntity > 0 && iEntity <= MaxClients && IsValidClient(iEntity) && IsPlayerAlive(iEntity))
	{
		if (!g_bInSpawn[iEntity])
			g_bInSpawn[iEntity] = true;
			
		// if (IsFakeClient(iEntity))
		// 	g_flSpawnTime[iEntity] = GetEngineTime();
	}
}

public Action Hook_LeaveSpawn(int iSpawn, int iEntity)
{
	if (iEntity > 0 && iEntity <= MaxClients && IsValidClient(iEntity) && IsPlayerAlive(iEntity))
	{
		if (g_bInSpawn[iEntity])
			g_bInSpawn[iEntity] = false;
			
		if (IsFakeClient(iEntity))
			g_flSpawnTime[iEntity] = -1.0;
	}
}

public Action Timer_CheckRobotInSpawn(Handle hTimer)
{
	if (g_flStuck[0] != 0.0 || g_flStuck[1] != 0.0 || g_flStuck[2] != 0.0)
	{
		for (int i = 0; i < MaxClients; i++)
		{
			if (IsValidClient(i) && IsFakeClient(i) && IsPlayerAlive(i))
			{
				if (g_flSpawnTime[i] > 0.0 && GetEngineTime() - g_flSpawnTime[i] >= MAX_SPAWN_IDLE_TIME)
				{
					EmitSoundToAll(SND_TELEPORT, i);
					TF2_AddCondition(i, TFCond_Ubercharged, 1.0);
					
					PrintToServer("%s Bot %i is stuck in spawn for too long. Teleporting him outside..", LOG_TAG, i);
					TeleportEntity(i, g_flStuck, NULL_VECTOR, NULL_VECTOR);
					
					g_flSpawnTime[i] = -1.0;
				}
			}
		}
	}
}

public Action Hook_StartUpgrade(int iEntity, int iClient)
{
	if (IsValidClient(iClient))
		Client_SetUpgrading(iClient, true);
}

public Action Hook_EndUpgrade(int iEntity, int iClient)
{
	if (IsValidClient(iClient))
		Client_SetUpgrading(iClient, false);
}

// public void Hook_StartCap(const char[] sOutput, int iCaller, int iActivator, float flDelay)
// {
// 	g_iCPCappedSave = g_iCPCapped;
// 	g_iCPCapped = iCaller;
// }

// public void Hook_EndCap(const char[] sOutput, int iCaller, int iActivator, float flDelay)
// {
// 	g_iCPCapped = g_iCPCappedSave;
// }

public Action Hook_BombTouch(int iEntity, int iPlayer)
{
	if (g_bIsDecoyBombMode())
		return Plugin_Handled;
		
	return Plugin_Continue;
}

public Action Hook_BombTransmit(int iEntity, int iClient)
{
	if (g_bIsDecoyBombMode())
		return Plugin_Handled;
		
	return Plugin_Continue;
}

public Action Hook_ResupplyOutlineTransmit(int iEntity, int iClient)
{
	if (!MvM_IsBetweenWaves())
		return Plugin_Handled;
		
	return Plugin_Continue;
}

public Action Hook_MasterSpawn(int iEntity)
{
	if (g_bIs5CP())
		DispatchKeyValue(iEntity, "cpm_restrict_team_cap_win", "1");
}

public Action Hook_RoundTimerSpawn(int iEntity)
{
	if (g_bIsKOTH())
	{
		DispatchKeyValue(iEntity, "ShowInHUD", "0");
		PrintToServer("%s Disabled hud in round timer entity (%i)", LOG_TAG, iEntity);
	}
}

public Action Hook_CaptureAreaSpawn(int iEntity)
{
	if (g_bIs5CP() || g_bIsAD())
	{
		DispatchKeyValue(iEntity, "area_time_to_cap", CP_TIME_TO_CAP);
		PrintToServer("%s Set point %i capture time to %s seconds.", LOG_TAG, iEntity, CP_TIME_TO_CAP);
	}
}

public Action Hook_GameRoundWinSpawn(int iEntity)
{
	if (g_bIsPL())
		DispatchKeyValue(iEntity, "force_map_reset ", "0");
	else
		DispatchKeyValue(iEntity, "force_map_reset ", "1");
}

public void OnEntityCreated(int iEntity, const char[] sClassname)
{
	if (StrEqual(sClassname, "info_player_teamspawn", false))
	{
		if (GetEntProp(iEntity, Prop_Send, "m_iTeamNum") == TEAM_ROBOTS)
		{
			SetEntPropString(iEntity, Prop_Data, "m_iName", "spawnbot");
		}
	}
	
	else if (StrEqual(sClassname, "tf_logic_player_destruction", false))
	{
		AcceptEntityInput(iEntity, "Kill");
	}
	
	else if (StrEqual(sClassname, "tf_logic_koth", false))
	{
		SDKHook(iEntity, SDKHook_Spawn, Hook_KothLogicSpawn);
	}
	
	else if (StrEqual(sClassname, "tf_logic_arena", false))
	{
		SDKHook(iEntity, SDKHook_Spawn, Hook_ArenaLogicSpawn);
	}
	
	else if (StrEqual(sClassname, "func_respawnroom", false))
	{
		SDKHook(iEntity, SDKHook_StartTouch, Hook_EnterSpawn);
		SDKHook(iEntity, SDKHook_EndTouch, Hook_LeaveSpawn);
	}
	
	else if (StrEqual(sClassname, "func_regenerate"))
	{
		SDKHook(iEntity, SDKHook_StartTouch, Hook_StartUpgrade);
		SDKHook(iEntity, SDKHook_EndTouch, Hook_EndUpgrade);
	}
	
	else if (StrEqual(sClassname, "team_control_point_master", false))
	{
		if (g_bIs5CP())
			SDKHook(iEntity, SDKHook_Spawn, Hook_MasterSpawn);
	}
	
	else if (StrEqual(sClassname, "team_round_timer", false))
	{
		if (g_bIsKOTH())
			SDKHook(iEntity, SDKHook_Spawn, Hook_RoundTimerSpawn);
	}
	
	else if (StrEqual(sClassname, "trigger_capture_area", false))
	{
		if (g_bIs5CP() || g_bIsAD())
			SDKHook(iEntity, SDKHook_Spawn, Hook_CaptureAreaSpawn);
	}
	
	else if (StrEqual(sClassname, "game_round_win"))
	{
		SDKHook(iEntity, SDKHook_Spawn, Hook_GameRoundWinSpawn);
	}
	
	else if (StrEqual(sClassname, "tank_boss"))
	{
		SDKHook(iEntity, SDKHook_SpawnPost, Hook_TankSpawned);
		SDKHook(iEntity, SDKHook_OnTakeDamage, Hook_TankDamaged);
	}
}

public void OnEntityRemoved(int iEntity, const char[] sClassname)
{
	if (StrEqual(sClassname, "tf_logic_koth", false))
	{
		SDKUnhook(iEntity, SDKHook_Spawn, Hook_KothLogicSpawn);
	}
	
	else if (StrEqual(sClassname, "tf_logic_arena", false))
	{
		SDKUnhook(iEntity, SDKHook_Spawn, Hook_ArenaLogicSpawn);
	}
	
	else if (StrEqual(sClassname, "func_respawnroom", false))
	{
		SDKUnhook(iEntity, SDKHook_StartTouch, Hook_EnterSpawn);
		SDKUnhook(iEntity, SDKHook_EndTouch, Hook_LeaveSpawn);
	}
	
	else if (StrEqual(sClassname, "func_regenerate"))
	{
		SDKUnhook(iEntity, SDKHook_StartTouch, Hook_StartUpgrade);
		SDKUnhook(iEntity, SDKHook_EndTouch, Hook_EndUpgrade);
	}
	
	else if (StrEqual(sClassname, "team_control_point_master", false))
	{
		if (g_bIs5CP())
			SDKUnhook(iEntity, SDKHook_Spawn, Hook_MasterSpawn);
	}
	
	else if (StrEqual(sClassname, "team_round_timer", false))
	{
		if (g_bIsKOTH())
			SDKUnhook(iEntity, SDKHook_Spawn, Hook_RoundTimerSpawn);
	}
	
	else if (StrEqual(sClassname, "trigger_capture_area", false))
	{
		if (g_bIs5CP())
			SDKUnhook(iEntity, SDKHook_Spawn, Hook_CaptureAreaSpawn);
	}
	
	else if (StrEqual(sClassname, "game_round_win"))
	{
		SDKUnhook(iEntity, SDKHook_Spawn, Hook_GameRoundWinSpawn);
	}
}

public void OnEntityDestroyed(int iEntity)
{
	char sClassname[32];
	Entity_GetClassName(iEntity, sClassname, sizeof(sClassname));
	
	if (StrEqual(sClassname, "tank_boss"))
	{
		PrintToServer("%s Tank %s (%i) has been destroyed.", LOG_TAG, sClassname, iEntity);
		CreateTimer(1.0, Timer_CheckTanks, _, TIMER_FLAG_NO_MAPCHANGE);
	}
}

public void OnGameFrame()
{
	if (!g_bMapStarted)
		return;
		
	int
		iParent = -1;
		
	bool
		bBoss = false,
		bNextCp = false;
		
	for (int i = 0; i < sizeof(g_sCredits); i++)
	{
		int iCash = -1;
		while ((iCash = FindEntityByClassname(iCash, g_sCredits[i])) != -1)
		{
			int iRespawnRoom = -1;
			while ((iRespawnRoom = FindEntityByClassname(iRespawnRoom, "func_respawnroom")) != -1)
			{
				Trace_CheckCreditTouch(iRespawnRoom, iCash);
			}
		}
	}
	
	AOT_OpenDoors();
	if (g_bIsPL())
	{
		char sTargetName[128];
		while ((iParent = FindEntityByClassname(iParent, "func_tracktrain")) != -1)
		{
			GetEntPropString(iParent, Prop_Data, "m_iName", sTargetName, sizeof(sTargetName));
			if (StrEqual(g_sPayloadTargets[g_iCurrentStage], "") || (!StrEqual(g_sPayloadTargets[g_iCurrentStage], "") && StrEqual(g_sPayloadTargets[g_iCurrentStage],sTargetName)))
			{
				break;
			}
		}
		
		int iTank = -1;
		while ((iTank = FindEntityByClassname(iTank, "tank_boss")) != -1)
		{
			int iCart = -1;
			while ((iCart = FindEntityByClassname(iCart, "func_tracktrain")) != -1)
			{
				float flPos[3];
				GetEntPropVector(iCart, Prop_Send, "m_vecOrigin", flPos);
				
				SetEntProp(iCart, Prop_Send, "m_nSolidType", 0);
				// SetEntProp(iCart, Prop_Data, "m_CollisionGroup", 1);
				
				DispatchKeyValueVector(iTank, "origin", flPos);
				TeleportEntity(iTank, flPos, NULL_VECTOR, NULL_VECTOR);
				
				float flSpeedTank = GetEntPropFloat(iTank, Prop_Data, "m_speed");
				// float flSpeedTank = 75.0
				SetVariantFloat(flSpeedTank);
				AcceptEntityInput(iCart, "SetSpeedDir");
				
				PrintToServer("%s Set the payload cart (%i) speed to %.1f", LOG_TAG, iCart, flSpeedTank);
			}
		}
	}
	
	else if (g_bIsKOTH() || g_bIsArena())
	{
		while ((iParent = FindEntityByClassname(iParent, "merasmus")) != -1)
		{
			bBoss = true;
			break;
		}
		
		if (iParent == -1)
		{
			while ((iParent = FindEntityByClassname(iParent, "eyeball_boss")) != -1)
			{
				bBoss = true;
				break;
			}
		}
		
		if (iParent == -1)
		{
			while ((iParent = FindEntityByClassname(iParent, "team_control_point")) != -1)
			{
				break;
			}
		}
	}
	
	else if (g_bIs5CP())
	{
		int iTimeleft = FIVECP_CP_UNLOCK_TIME - RoundFloat(GetEngineTime() - g_fl5CPRoundStartTime) + 1;
		if (iTimeleft > 0)
			AOT_TeleportBombToRandomPlayer();
			
		else if (IsValidEntity(g_iFlag))
		{
			int iPoint = -1;
			if (IsValidEntity(g_iCPCapping))
				iPoint = g_iCPCapping;
			else if (IsValidEntity(g_iCPCapped))
				iPoint = g_iCPCapped;
			else
			{
				iPoint = AOT_GetNextCP();
				bNextCp = true;
			}
			
			if (IsValidEntity(iPoint))
			{
				float vPointPos[3];
				
				bool bCustomPos = false;
				if (bNextCp)
					bCustomPos = AOT_GetNextCPCustomPos(iPoint, vPointPos);
					
				if (!bCustomPos)
					GetEntPropVector(iPoint, Prop_Send, "m_vecOrigin", vPointPos);
					
				int iContestor = AOT_GetNearestPlayerFromEntity(iPoint);
				if (IsValidClient(iContestor))
					GetEntPropVector(iContestor, Prop_Send, "m_vecOrigin", vPointPos);
					
				TeleportEntity(g_iFlag, vPointPos, NULL_VECTOR, NULL_VECTOR);
			}
		}
	}
	
	else if (g_bIsAD())
	{
		iParent = AOT_GetNextCP();
		bNextCp = true;
	}
	
	if (IsValidEntity(iParent))
	{
		float flPos[3];
		GetEntPropVector(iParent, Prop_Send, "m_vecOrigin", flPos);
		
		if (g_bIsDecoyBombMode())
		{
			AOT_TeleportZoneToRandomPlayer();
			if (IsValidEntity(g_iFlag))
			{
				int iTimeleft = KOTH_CP_UNLOCK_TIME - RoundFloat(GetEngineTime() - g_flKOTHRoundStartTime) + 1;
				if ((g_bIsKOTH() && iTimeleft > 0) || g_bIsArena())
					AOT_TeleportBombToRandomPlayer();
					
				else if (AOT_BombShouldBeAtPoint())
				{
					bool bCustomPos = false;
					if (bNextCp)
						bCustomPos = AOT_GetNextCPCustomPos(iParent, flPos);
						
					if (!bCustomPos)
						GetEntPropVector(iParent, Prop_Send, "m_vecOrigin", flPos);
						
					if (!bBoss)
					{
						int iContestor = AOT_GetNearestPlayerFromEntity(iParent);
						if (IsValidClient(iContestor))
							GetEntPropVector(iContestor, Prop_Send, "m_vecOrigin", flPos);
					}
					
					TeleportEntity(g_iFlag, flPos, NULL_VECTOR, NULL_VECTOR);
				}
				
				else
				{
					AOT_TeleportBombToRandomPlayer();
				}
			}
		}
		
		else if (g_bIsCTF())
		{
			if (IsValidEntity(g_iZone))
				TeleportEntity(g_iZone, g_vCTFRedFlagPos, NULL_VECTOR, NULL_VECTOR);
		}
		
		else
		{
			if (IsValidEntity(g_iZone))
				TeleportEntity(g_iZone, flPos, NULL_VECTOR, NULL_VECTOR);
		}
	}
}

public Action OnPlayerRunCmd(int iClient, int &iButtons, int &iImpulse, float fVel[3], float fAng[3], int &iWeapon)
{
	if (!IsPlayerAlive(iClient))
		return Plugin_Continue;
		
	if (g_bUpgrading[iClient] && (iButtons & (IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT) || (g_flUpgradingAngle[iClient][0] != fAng[0] || g_flUpgradingAngle[iClient][1] != fAng[1])))
	{
		Client_SetUpgrading(iClient, false);
	}
	
	if (!IsFakeClient(iClient))
		return Plugin_Continue;
		
	float flModelScale = GetEntPropFloat(iClient, Prop_Send, "m_flModelScale");
	if (!g_bResized[iClient])
		g_flModelScale[iClient] = flModelScale;
		
	// default player mins/maxs (flModelScale 1.0)
	float flMins[3] = {-24.0, -24.0, 0.0};
	float flMaxs[3] = {24.0, 24.0, 82.0};
	
	ScaleVector(flMaxs, g_flModelScale[iClient]);
	ScaleVector(flMins, g_flModelScale[iClient]);
	
	float flPosition[3], flAngles[3];
	GetClientAbsOrigin(iClient, flPosition);
	GetClientEyeAngles(iClient, flAngles);
	flAngles[0] = 0.0;
	
	flMaxs[0] += 2.5;
	flMaxs[1] += 2.5;
	flMins[0] -= 2.5;
	flMins[1] -= 2.5;
	
	Handle TraceRay = TR_TraceHullFilterEx(flPosition, flPosition, flMins, flMaxs, MASK_ALL, TraceFilterSelf, iClient);
	bool bHit = TR_DidHit(TraceRay);
	delete TraceRay;
	
	float flOriginalPos[3];
	GetClientAbsOrigin(iClient, flOriginalPos);
	
	if (bHit && flModelScale > 1.0)
	{
		float flNewScale = flModelScale - BODY_SCALE_RATE;
		char sNewScale[8];
		FloatToString(flNewScale, sNewScale, sizeof(sNewScale));
		
		SetVariantString(sNewScale);
		AcceptEntityInput(iClient, "SetModelScale");
		
		if (flNewScale <= 1.0)
		{
			SetVariantString("1.0");
			AcceptEntityInput(iClient, "SetModelScale");
		}
		
		g_bResized[iClient] = true;
	}
	
	else if (!bHit && flModelScale < g_flModelScale[iClient])
	{
		float flNewScale = flModelScale + BODY_SCALE_RATE;
		char sNewScale[8];
		FloatToString(flNewScale, sNewScale, sizeof(sNewScale));
		
		SetVariantString(sNewScale);
		AcceptEntityInput(iClient, "SetModelScale");
			
		if (flNewScale >= g_flModelScale[iClient])
		{
			g_bResized[iClient] = false;
		}
	}
	
	return Plugin_Continue;
}