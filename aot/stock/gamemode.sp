/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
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