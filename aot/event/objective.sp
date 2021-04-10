/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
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