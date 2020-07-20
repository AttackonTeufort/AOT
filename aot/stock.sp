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
 *		TF2
 *		
 *	==============================================================================================================================================================
**/

stock int TF2_GetObjectiveResource()
{
	static int iRefObj = 0;
	
	if (iRefObj != 0)
	{
		int iObj = EntRefToEntIndex(iRefObj);
		if (iObj > MaxClients)
			return iObj;
		
		iRefObj = 0;
	}
	
	int iObj = FindEntityByClassname(MaxClients+1, "tf_objective_resource");
	if (iObj > MaxClients)
		iRefObj = EntIndexToEntRef(iObj);
	
	return iObj;
}

/**
 *	==============================================================================================================================================================
 *		
 *		Mann vs Machine
 *		
 *	==============================================================================================================================================================
**/

stock char[] MvM_GetMissionName()
{
	char sMission[PLATFORM_MAX_PATH];
	if (GameRules_GetProp("m_bPlayingMannVsMachine"))
	{
		GetEntPropString(FindEntityByClassname(-1, "tf_objective_resource"), Prop_Send, "m_iszMvMPopfileName", sMission, sizeof(sMission));
		ReplaceString(sMission, sizeof(sMission), "scripts/population/", "", false);
		ReplaceString(sMission, sizeof(sMission), ".pop", "", false);
	}
	
	return sMission;
}

stock int MvM_GetCurrentWave()
{
	int iEnt = FindEntityByClassname(-1, "tf_objective_resource");
	return GetEntProp(iEnt, Prop_Send, "m_nMannVsMachineWaveCount");
}

stock int MvM_GetTotalWaves()
{
	int iEnt = FindEntityByClassname(-1, "tf_objective_resource");
	return GetEntProp(iEnt, Prop_Send, "m_nMannVsMachineMaxWaveCount");
}

stock bool MvM_IsBetweenWaves()
{
	int iObjectiveResource = TF2_GetObjectiveResource();
	if (iObjectiveResource > MaxClients)
	{
		return view_as<bool>(GetEntProp(iObjectiveResource, Prop_Send, "m_bMannVsMachineBetweenWaves"));
	}
	
	return false;
}

stock void MvM_SetBetweenWaves(bool bIsBetween)
{
	int iObjectiveResource = TF2_GetObjectiveResource();
	if (iObjectiveResource > MaxClients)
	{
		SetEntProp(iObjectiveResource, Prop_Send, "m_bMannVsMachineBetweenWaves", view_as<int>(bIsBetween));
	}
}

stock void MvM_WaveSummary()
{
	int iStats = FindEntityByClassname(INVALID_ENT_REFERENCE, "tf_mann_vs_machine_stats");
	if (iStats != INVALID_ENT_REFERENCE)
	{
		PrintToServer("%s Wave end summary has been displayed.", LOG_TAG);
		SDKCall(g_hSDKRoundEventWaveEnd, iStats, true);
	}
}

// if success = true, the RED team was successful, otherwise the RED team failed and the wave will start over
stock void MvM_ForceWaveEnd(bool bSuccess)
{
	AOT_StopWaveMusic();
	if (bSuccess)
	{
		for (int i = 1; i < MaxClients; i++)
		{
			if (IsValidClient(i) && IsFakeClient(i))
				ForcePlayerSuicide(i);
		}
	}
	
	int iManager = FindEntityByClassname(INVALID_ENT_REFERENCE, "info_populator");
	if (iManager != INVALID_ENT_REFERENCE)
	{
		// true if the RED team was successful, false if the RED team failed
		SDKCall(g_hSDKWaveEnd, iManager, bSuccess);
		AOT_ResetCPIconPositions();
	}
	
	MvM_WaveSummary();
}

stock void MvM_ForceVictory()
{
	g_bMissionComplete = true;
	ServerCommand("sv_cheats 1; tf_mvm_force_victory; sv_cheats 0");
	
	CreateTimer(20.0, Timer_MissionComplete, _, TIMER_FLAG_NO_MAPCHANGE);
	PrintCenterTextAll("The map will change in 20 seconds");
	
	EmitSoundToAll(SND_VICTORY);
}

stock void MvM_ForceInitialize()
{
	int iManager = FindEntityByClassname(INVALID_ENT_REFERENCE, "info_populator");
	if (iManager != INVALID_ENT_REFERENCE)
	{
		SDKCall(g_hSDKInitialize, iManager);
	}
}

public Action MvM_ResetMap(Handle hTimer)
{
	float
		flLastPos[MAXPLAYERS+1][3],
		flLastAng[MAXPLAYERS+1][3];
		
	for (int i = 0; i < MaxClients; i++)
	{
		if (IsValidClient(i) && !IsFakeClient(i) && IsPlayerAlive(i))
		{
			GetEntPropVector(i, Prop_Send, "m_vecOrigin", flLastPos[i]);
			GetEntPropVector(i, Prop_Data, "m_angRotation", flLastAng[i]);
		}
	}
	
	int iManager = FindEntityByClassname(INVALID_ENT_REFERENCE, "info_populator");
	if (iManager != INVALID_ENT_REFERENCE)
	{
		SDKCall(g_hSDKResetMap, iManager);
	}
	
	for (int i = 0; i < MaxClients; i++)
	{
		if (IsValidClient(i) && !IsFakeClient(i) && IsPlayerAlive(i))
			TeleportEntity(i, flLastPos[i], flLastAng[i], NULL_VECTOR);
	}
}

stock void MvM_SetCheckpoint(int iWave)
{
	int iManager = FindEntityByClassname(INVALID_ENT_REFERENCE, "info_populator");
	if (iManager != INVALID_ENT_REFERENCE)
	{
		SDKCall(g_hSDKSetCheckpoint, iManager, iWave);
	}
}

stock void MvM_RestoreCheckpoint()
{
	int iManager = FindEntityByClassname(INVALID_ENT_REFERENCE, "info_populator");
	if (iManager != INVALID_ENT_REFERENCE)
	{
		SDKCall(g_hSDKRestoreCheckpoint, iManager);
	}
}

stock void MvM_SetMissionName(char[] sMission)
{
	int iManager = FindEntityByClassname(INVALID_ENT_REFERENCE, "info_populator");
	if (iManager != INVALID_ENT_REFERENCE)
	{
		char sFormat[PLATFORM_MAX_PATH];
		Format(sFormat, sizeof(sFormat), "scripts/population/%s.pop", sMission);
		
		SDKCall(g_hSDKSetPopulationFilename, iManager, sFormat);
	}
}

stock void MvM_RandomMission()
{
	Handle hMissions = GetPopfilesForMap();
	if (hMissions != INVALID_HANDLE)
	{
		int iSize = GetArraySize(hMissions);
		if (iSize > 0)
		{
			int i = GetRandomInt(0, iSize - 1);
			
			char sMission[255];
			GetArrayString(hMissions, i, sMission, sizeof(sMission));
			ServerCommand("tf_mvm_popfile %s", sMission);
			// MvM_SetMissionName(sMission);
			
			PrintToServer("%s Updated mission to '%s'.", LOG_TAG, sMission);
		}
	}
	
	else
		PrintToServer("%s Invalid mission.", LOG_TAG);
}

stock void MvM_ForceWaveRestart(int iTeam)
{
	if (GameRules_GetRoundState() != RoundState_RoundRunning)
	{
		return;
	}
	
	AOT_StopWaveMusic();
	if (iTeam == TEAM_ROBOTS)
	{
		int iEnt = -1;
		char sRelay[64];
		while ((iEnt = FindEntityByClassname(iEnt, "logic_relay")) != -1)
		{
			GetEntPropString(iEnt, Prop_Data, "m_iName", sRelay, sizeof(sRelay));
			if (StrEqual(sRelay, "boss_deploy_relay"))
			{
				AcceptEntityInput(iEnt, "Trigger");
				return;
			}
		}
		
		EmitSoundToAll(SND_BOMB_CAP);
	}
	
	int iEnt = -1;
	iEnt = FindEntityByClassname(-1, "game_round_win");
	if (iEnt == -1)
	{
		iEnt = CreateEntityByName("game_round_win");
		if (g_bIsPL())
			DispatchKeyValue(iEnt, "force_map_reset ", "0");
		else
			DispatchKeyValue(iEnt, "force_map_reset ", "1");
	}
	
	SetVariantInt(iTeam);
	AcceptEntityInput(iEnt, "SetTeam");
	AcceptEntityInput(iEnt, "RoundWin");
	
	MvM_SetCheckpoint(MvM_GetCurrentWave() - 1);
	AOT_ResetCPIconPositions();
}

stock void MvM_GiveBonusCredits()
{
	ShowGameMessage("Your team received a $200 bonus for a successful capture", "ico_notify_highfive", 5.0);
	for (int i = 1; i <= MaxClients; i++)
	{
		if (IsValidClient(i) && !IsFakeClient(i))
			SetEntProp(i, Prop_Send, "m_nCurrency", GetEntProp(i, Prop_Send, "m_nCurrency") + CAP_BONUS_CASH);
	}
}

/**
 *	==============================================================================================================================================================
 *		
 *		Players
 *		
 *	==============================================================================================================================================================
**/

stock bool Client_NotInScore(int iClient)
{
	return !(GetClientButtons(iClient) & IN_SCORE);
}

stock int GetPlayerCount(bool bIgnoreBots = true)
{
	int iCount = 0;
	for (int i = 1; i <= MaxClients; i++)
	{
		if (IsValidClient(i) && (!bIgnoreBots || (bIgnoreBots && !IsFakeClient(i))) && GetClientTeam(i) != 1)
			iCount++;
	}
	
	return iCount;
}

stock int GetAlivePlayerCount()
{
	int iCount = 0;
	for (int i = 1; i <= MaxClients; i++)
	{
		if (IsValidClient(i) && !IsFakeClient(i) && IsPlayerAlive(i) && GetClientTeam(i) == TEAM_HUMANS)
			iCount++;
	}
	
	return iCount;
}

stock int GetRandomAlivePlayer(bool bSpawnCheck = false)
{
	int[] iClients = new int[MaxClients+1]; int iCount;
	for (int i = 1; i <= MaxClients; i++)
		if (IsValidClient(i) && !IsFakeClient(i) && IsPlayerAlive(i) && GetClientTeam(i) == TEAM_HUMANS && (!bSpawnCheck || bSpawnCheck && !g_bInSpawn[i]))
			iClients[iCount++] = i;
	return (iCount == 0) ? -1 : iClients[GetRandomInt(0, iCount-1)];
}

stock bool IsValidClient(int iClient, bool bReplay = true)
{
	if (iClient <= 0 || iClient > MaxClients || !IsClientInGame(iClient))
		return false;
	if (bReplay && (IsClientSourceTV(iClient) || IsClientReplay(iClient)))
		return false;
	return true;
}

/**
 *	==============================================================================================================================================================
 *		
 *		Entities
 *		
 *	==============================================================================================================================================================
**/

stock bool Client_IsNearDispenser(int iClient)
{
	float flClientPos[3];
	GetClientAbsOrigin(iClient, flClientPos);
	
	int iEntity = -1;
	while ((iEntity = FindEntityByClassname(iEntity, "obj_dispenser")) != -1)
	{
		if (GetClientTeam(iClient) != GetEntProp(iEntity, Prop_Send, "m_iTeamNum"))
			continue;
			
		float flObjPos[3];
		GetEntPropVector(iEntity, Prop_Data, "m_vecOrigin", flObjPos);
		
		if (GetVectorDistance(flClientPos, flObjPos) <= 100.0)
			return true;
	}
	
	return false;
}

stock void StopTheSound(char[] sSound)
{
	if (StrEqual(sSound, ""))
		EmitSoundToAll("vo/null.mp3", _, _, _, SND_STOPLOOPING, _, _, _, _, _, _, _);
	else
		EmitSoundToAll(sSound, _, _, _, SND_STOPLOOPING, _, _, _, _, _, _, _);
}

stock void FindNearestGround(int iEntity)
{
	float flPos[3];
	GetEntPropVector(iEntity, Prop_Send, "m_vecOrigin", flPos);
	
	float flArea[3]
	flArea[0] = flPos[0];
	flArea[1] = flPos[1];
	flArea[2] = -900000000000000.0
	
	Handle hTrace = TR_TraceRayFilterEx(flPos, flArea, MASK_SHOT, RayType_EndPoint, FilterSCP, iEntity);
	if (TR_DidHit(hTrace))
	{
		float flEndPos[3];
		TR_GetEndPosition(flEndPos, hTrace);
		
		float flFinalPos[3];
		flFinalPos[0] = flPos[0];
		flFinalPos[1] = flPos[1];
		flFinalPos[2] = flEndPos[2];
		
		TeleportEntity(iEntity, flFinalPos, NULL_VECTOR, NULL_VECTOR)
	}
	
	CloseHandle(hTrace);
}

public bool FilterSCP(int iEntity, int iContentsMask, any data)
{
	if (iEntity == data)
		return false;
		
	return true;
}

stock bool TraceFilterSelf(int iEntity, int iContentsMask, any iSelf)
{
	if (iEntity == iSelf || iEntity > MaxClients || (iEntity >= 1 && iEntity <= MaxClients))
		return false;
		
	return true;
}

/**
 *	==============================================================================================================================================================
 *		
 *		Gamemode
 *		
 *	==============================================================================================================================================================
**/

stock int AOT_FindCPByIndex(int iIndex)
{
	PrintToServer("%s Trying to find control point from index (%i)", LOG_TAG, iIndex);
	
	int iCP = -1;
	while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
	{
		if (GetEntProp(iCP, Prop_Data, "m_iPointIndex") == iIndex)
		{
			PrintToServer("%s Found matching control point index (%i): %i", LOG_TAG, iIndex, iCP);
			return iCP;
		}
	}
	
	return -1;
}

stock int AOT_GetCenterCP()
{
	int iCP = -1;
	while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
	{
		if (GetEntProp(iCP, Prop_Send, "m_iTeamNum") == TEAM_NONE)
		{
			return iCP;
		}
	}
	
	return -1;
}

stock int AOT_GetCapturedCPCount(int iTeam)
{
	int
		iCount = 0,
		iCP = -1;
		
	while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
	{
		if (GetEntProp(iCP, Prop_Send, "m_iTeamNum") == iTeam)
		{
			iCount++;
		}
	}
	
	return iCount;
}

stock int AOT_GetTotalCPCount()
{
	int
		iCount = 0,
		iCP = -1;
		
	while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
	{
		iCount++;
	}
	
	return iCount;
}

stock int AOT_GetPreviousCP()
{
	if (g_bIsPL())
	{
		int iCP = -1;
		while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
		{
			if (GetEntProp(iCP, Prop_Data, "m_iPointIndex") == AOT_GetCapturedCPCount(TEAM_ROBOTS) - 1)
			{
				PrintToServer("%s Found last control point (%i)", LOG_TAG, iCP);
				return iCP;
			}
		}
	}
	
	return -1;
}

stock int AOT_GetNextCP()
{
	if (g_bIs5CP() || g_bIsAD())
	{
		for (int i = 0; i < AOT_GetTotalCPCount(); i++)
		{
			int iCP = -1;
			while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
			{
				if (GetEntProp(iCP, Prop_Data, "m_iPointIndex") == i)
				{
					if (GetEntProp(iCP, Prop_Send, "m_iTeamNum") != TEAM_ROBOTS)
					{
						return iCP;
					}
				}
			}
		}
	}
	
	return -1;
}

stock bool AOT_GetNextCPCustomPos(int iCP, float flPos[3])
{
	if (g_bIs5CP() || g_bIsAD())
	{
		int iIndex = GetEntProp(iCP, Prop_Data, "m_iPointIndex");
		if (g_flPoints[iIndex][0] != 0.0 || g_flPoints[iIndex][1] != 0.0 || g_flPoints[iIndex][2] != 0.0)
		{
			flPos[0] = g_flPoints[iIndex][0];
			flPos[1] = g_flPoints[iIndex][1];
			flPos[2] = g_flPoints[iIndex][2];
			
			return true;
		}
	}
	
	return false;
}

stock int AOT_GetNearestPlayerFromEntity(int iEntity)
{
	for (int i = 0; i < MaxClients; i++)
	{
		if (IsValidClient(i) && !IsFakeClient(i) && IsPlayerAlive(i) && GetClientTeam(i) == TEAM_HUMANS && !g_bInSpawn[i])
		{
			float flClientPos[3];
			GetEntPropVector(i, Prop_Send, "m_vecOrigin", flClientPos);
			
			float flEntPos[3];
			GetEntPropVector(iEntity, Prop_Send, "m_vecOrigin", flEntPos);
			
			if (GetVectorDistance(flClientPos, flEntPos, false) / 50.0 <= 10.0)
			{
				// PrintToServer("%s Player %N is too near an entity.", LOG_TAG, i);
				return i;
			}
		}
	}
	
	return -1;
}

stock bool g_bIsDecoyBombMode()
{
	return (g_bIsPL() || g_bIsAD() || g_bIs5CP() || g_bIsKOTH() || g_bIsArena());
}

stock bool g_bIsArena()
{
	char sMap[256];
	GetCurrentMap(sMap, sizeof(sMap));
	
	return (StrContains(sMap, "arena_") != -1);
}

stock bool g_bIsCTF()
{
	char sMap[256];
	GetCurrentMap(sMap, sizeof(sMap));
	
	return (StrContains(sMap, "ctf_") != -1);
}

stock bool g_bIsPD()
{
	char sMap[256];
	GetCurrentMap(sMap, sizeof(sMap));
	
	return (StrContains(sMap, "pd_") != -1);
}

stock bool g_bIsPL()
{
	char sMap[256];
	GetCurrentMap(sMap, sizeof(sMap));
	
	return (StrContains(sMap, "pl_") != -1 || StrContains(sMap, "plr_") != -1);
}

stock bool g_bIsKOTH()
{
	char sMap[256];
	GetCurrentMap(sMap, sizeof(sMap));
	
	return (StrContains(sMap, "koth_") != -1);
}

stock bool g_bIs5CP()
{
	char sMap[256];
	GetCurrentMap(sMap, sizeof(sMap));
	
	if (StrContains(sMap, "cp_") != -1)
	{
		if (!g_bIsAD())
			return true;
	}
	
	return false;
}

stock bool g_bIsAD()
{
	return g_bAD;
}

stock TF2_GameMode TF2_DetectGameMode()
{
	if (GameRules_GetProp("m_bIsInTraining"))
		return TF2_GameMode_Training;
		 
	if (GameRules_GetProp("m_bIsInItemTestingMode"))
		return TF2_GameMode_ItemTest;
		
	if (GameRules_GetProp("m_bPlayingSpecialDeliveryMode"))
		return TF2_GameMode_SD;
		
	if (GameRules_GetProp("m_bPlayingMannVsMachine"))
		return TF2_GameMode_MvM;
		
	if (GameRules_GetProp("m_bPlayingKoth"))
		return TF2_GameMode_KOTH;
		
	int iGameType = GameRules_GetProp("m_nGameType");
	switch (iGameType)
	{
		case TF2_GameType_CTF: return TF2_GameMode_CTF;
		case TF2_GameType_CP:
		{
			// check for multi-stage maps first
			int iRoundCount = 0;
			int iRoundCP = -1;
			int iPriority = -1;
			
			int iRestrictWinner = -1;
			int iRestrictCount = 0;
			
			while ((iRoundCP = FindEntityByClassname(iRoundCP, "team_control_point_round")) != -1)
			{
				iRoundCount++;
				
				iRestrictWinner = GetEntProp(iRoundCP, Prop_Data, "m_iInvalidCapWinner");
				if (iRestrictWinner > 1)
					iRestrictCount++;
					
				int iNewPriority = GetEntProp(iRoundCP, Prop_Data, "m_nPriority");
				if (iNewPriority > iPriority)
					iPriority = iNewPriority;
					
				else if (iNewPriority == iPriority)
				{
					// Only TC maps have multiple rounds with the same priority, and it's the highest priority
					// Sadly, this will fail to detect push/pull TC maps
					return TF2_GameMode_TC;
				}
			}
			
			// all rounds have a winner restriction, so it must be a A/D cp map
			if (iRoundCount > 1 && iRoundCount == iRestrictCount)
				return TF2_GameMode_ADCP;
				
			else if (iRoundCount > 1)
			{
				// we had multiple rounds, but not all of them were restricted..
				// must be a push/pull TC map
				return TF2_GameMode_TC;
			}
			
			// now for single round maps.. same check on control point master
			int iMasterCP = FindEntityByClassname(-1, "team_control_point_master");
			if (iMasterCP > -1)
			{
				iRestrictWinner = GetEntProp(iMasterCP, Prop_Data, "m_iInvalidCapWinner");
				
				// single round restricted are always A/D (gorge, gravelpit)
				if (iRestrictWinner > 1)
					return TF2_GameMode_ADCP;
			}
			
			return TF2_GameMode_5CP;
		}
		
		case TF2_GameType_PL:
		{
			if (FindEntityByClassname(-1, "tf_logic_multiple_escort") > -1)
				return TF2_GameMode_PLR;
				
			return TF2_GameMode_PL;
		}
		
		case TF2_GameType_Arena:
			return TF2_GameMode_Arena;
	}
	
	return TF2_GameMode_Unknown;
}