/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

stock void AOT_5CPResetPoints()
{
	if (g_bIs5CP())
	{
		int iCP = -1;
		while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
		{
			int iDefaultOwner = GetEntProp(iCP, Prop_Data, "m_iDefaultOwner");
			SetVariantInt(iDefaultOwner);
			AcceptEntityInput(iCP, "SetOwner", 0, 0);
			
			if (iDefaultOwner == TEAM_NONE)
			{
				SetVariantInt(1);
				AcceptEntityInput(iCP, "SetLocked");
			}
			
			PrintToServer("%s 5CP point %i has been reset.", LOG_TAG, iCP);
		}
		
		CreateTimer(1.0, AOT_RestorePointSkins, _, TIMER_FLAG_NO_MAPCHANGE);
		
		g_iCPCapped = -1;
		g_iCPCapping = -1;
	}
}

// stock int AOT_GetNextCP()
// {
// 	if (g_bIs5CP())
// 	{
// 		int iCP = -1;
// 		while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
// 		{
// 			if (GetEntProp(iCP, Prop_Send, "m_iTeamNum") == TEAM_NONE)
// 				return iCP;
// 		}
		
// 		while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
// 		{
// 			if (GetEntProp(iCP, Prop_Send, "m_iTeamNum") == TEAM_HUMANS && GetEntProp(iCP, Prop_Data, "m_bLocked") == 0)
// 				return iCP;
// 		}
// 	}
	
// 	return -1;
// }

public Action Timer_5CPUnlockPoints(Handle hTimer)
{
	if (g_bIs5CP())
	{
		int iCP = AOT_GetCenterCP();
		if (IsValidEntity(iCP))
		{
			SetVariantInt(0);
			AcceptEntityInput(iCP, "SetLocked");
			
			ShowGameMessage("Control point has unlocked", "ico_notify_flag_moving_alt", 5.0);
			PrintToServer("%s 5CP point %i has unlocked.", LOG_TAG, iCP);
			
			DataPack hDatapack = new DataPack();
			WritePackFloat(hDatapack, 5.0);
			WritePackString(hDatapack, "leaderboard_dominated");
			WritePackString(hDatapack, "Capture all control points or eliminate all robots to win");
			CreateTimer(6.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
			
			hDatapack = new DataPack();
			WritePackFloat(hDatapack, 5.0);
			WritePackString(hDatapack, "ico_notify_flag_home_alt");
			WritePackString(hDatapack, "All control points will reset every wave");
			CreateTimer(11.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
			
			hDatapack = new DataPack();
			WritePackFloat(hDatapack, 5.0);
			WritePackString(hDatapack, "ico_notify_highfive");
			WritePackString(hDatapack, "Your team will receive a $200 bonus if you capture all 5 points");
			CreateTimer(16.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		}
		
		else
			PrintToServer("%s 5CP point %i could not be unlocked.", LOG_TAG, iCP);
	}
}

public Action AOT_5CPHud(Handle hTimer)
{
	int iTimeleft = FIVECP_CP_UNLOCK_TIME - RoundFloat(GetEngineTime() - g_fl5CPRoundStartTime) + 1;
	if (g_bIs5CP() && !MvM_IsBetweenWaves() && iTimeleft > 0)
	{
		int iObjectiveResource = TF2_GetObjectiveResource();
		if (iObjectiveResource > MaxClients)
		{
			if (GameRules_GetRoundState() == RoundState_RoundRunning && !MvM_IsBetweenWaves())
			{
				for (int i = 1; i <= MaxClients; i++)
				{
					if (IsValidClient(i) && !IsFakeClient(i) && Client_NotInScore(i))
					{
						SetHudTextParams(-1.0, 0.16, 1.1, 255, 255, 255, 255);
						ShowSyncHudText(i, g_hKOTHRedHud, "%02d:%02d", iTimeleft / 60, iTimeleft % 60);
					}
				}
			}
		}
		
		return Plugin_Continue;
	}
	
	return Plugin_Handled;
}