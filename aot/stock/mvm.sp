/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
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
		PrintToServer("%s Setting Checkpoint to Wave %i..", LOG_TAG, iWave);
	}
}

stock void MvM_RestoreCheckpoint()
{
	int iManager = FindEntityByClassname(INVALID_ENT_REFERENCE, "info_populator");
	if (iManager != INVALID_ENT_REFERENCE)
	{
		SDKCall(g_hSDKRestoreCheckpoint, iManager);
		PrintToServer("%s Restoring Checkpoint..", LOG_TAG);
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