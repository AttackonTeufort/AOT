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

public Action AOT_ArenaHud(Handle hTimer)
{
	if (g_bIsArena())
	{
		if (GameRules_GetRoundState() == RoundState_RoundRunning && !MvM_IsBetweenWaves())
		{
			for (int i = 1; i <= MaxClients; i++)
			{
				if (IsValidClient(i) && !IsFakeClient(i) && Client_NotInScore(i))
				{
					if (g_iArenaRespawnsLeft > 0)
						SetHudTextParams(1.0, -1.0, 1.1, 255, 255, 255, 255);
					else
						SetHudTextParams(1.0, -1.0, 1.1, 255, 75, 75, 255);
						
					ShowSyncHudText(i, g_hKOTHRedHud, "Lives Remaining:\n♥ x%i", g_iArenaRespawnsLeft);
				}
			}
		}
		
		for (int i = 1; i <= MaxClients; i++)
		{
			if (IsValidClient(i) && !IsFakeClient(i) && IsPlayerAlive(i) && Client_NotInScore(i))
			{
				SetHudTextParams(-1.0, 0.88, 1.1, 255, 255, 0, 255);
				if (MvM_IsBetweenWaves())
				{
					ShowSyncHudText(i, g_hKOTHBlueHud, "Call for MEDIC [E] to Upgrade");
				}
			}
		}
	}
	
	return Plugin_Continue;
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