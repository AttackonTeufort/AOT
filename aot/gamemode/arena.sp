/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

stock void AOT_ArenaLockPoints()
{
	if (g_bIsArena())
	{
		int iCP = -1;
		while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
		{
			SetVariantInt(1);
			AcceptEntityInput(iCP, "SetLocked");
			
			PrintToServer("%s Arena point has been locked.", LOG_TAG);
		}
	}
}

public void AOT_ArenaHud(int iClient)
{
	if (g_bIsArena())
	{
		if (GameRules_GetRoundState() == RoundState_RoundRunning && !MvM_IsBetweenWaves())
		{
			if (IsValidClient(iClient) && !IsFakeClient(iClient) && Client_NotInScore(iClient))
			{
				if (g_iArenaRespawnsLeft > 0)
					SetHudTextParams(1.0, -1.0, 1.1, 255, 255, 255, 255);
				else
					SetHudTextParams(1.0, -1.0, 1.1, 255, 75, 75, 255);
					
				ShowSyncHudText(iClient, g_hKOTHRedHud, "Lives Remaining:\n♥ x%i", g_iArenaRespawnsLeft);
			}
		}
		
		if (IsValidClient(iClient) && !IsFakeClient(iClient) && IsPlayerAlive(iClient) && Client_NotInScore(iClient))
		{
			SetHudTextParams(-1.0, 0.88, 1.1, 255, 255, 0, 255);
			if (MvM_IsBetweenWaves())
			{
				ShowSyncHudText(iClient, g_hKOTHBlueHud, "Call for MEDIC [E] to Upgrade");
			}
		}
	}
}

public Action AOT_ArenaLogic(Handle hTimer)
{
	if (g_bIsArena())
	{
		if (g_iArenaRespawnsLeft < 1)
		{
			g_iArenaRespawnsLeft = 0;
			if (GetAlivePlayerCount() > 0)
			{
				GameRules_SetPropFloat("m_TeamRespawnWaveTimes", 100.0, TEAM_HUMANS);
			}
			
			else
			{
				GameRules_SetPropFloat("m_TeamRespawnWaveTimes", 10.0, TEAM_HUMANS);
				MvM_ForceWaveRestart(TEAM_ROBOTS);
				
				return Plugin_Continue;
			}
		}
	}
	
	return Plugin_Continue;
}