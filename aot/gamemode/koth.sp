/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

stock void AOT_KOTHResetPoint()
{
	if (g_bIsKOTH())
	{
		int iCP = -1;
		while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
		{
			SetVariantInt(TEAM_NONE);
			AcceptEntityInput(iCP, "SetOwner", 0, 0);
			
			SetVariantInt(1);
			AcceptEntityInput(iCP, "SetLocked");
			
			g_iKOTHPointOwner = -1;
			PrintToServer("%s KOTH point has been set to neutral.", LOG_TAG);
		}
		
		CreateTimer(1.0, AOT_RestorePointSkins, _, TIMER_FLAG_NO_MAPCHANGE);
	}
}

public int AOT_KOTHCalculateTime()
{
	if (g_bIsKOTH())
	{
		char sMission[PLATFORM_MAX_PATH];
		Format(sMission, sizeof(sMission), MvM_GetMissionName());
		
		if (MvM_GetTotalWaves() > 5)
		{
			if (StrContains(sMission, "_666_") != -1)
				return KOTH_666_TIME * 60;
			else if (StrContains(sMission, "_exp_") != -1)
				return KOTH_EXP_TIME2 * 60;
			else if (StrContains(sMission, "_adv_") != -1)
				return KOTH_ADV_TIME2 * 60;
			else
				return KOTH_INT_TIME2 * 60;
		}
		
		else
		{
			if (StrContains(sMission, "_666_") != -1)
				return KOTH_666_TIME * 60;
			else if (StrContains(sMission, "_exp_") != -1)
				return KOTH_EXP_TIME * 60;
			else if (StrContains(sMission, "_adv_") != -1)
				return KOTH_ADV_TIME * 60;
			else
				return KOTH_INT_TIME * 60;
		}
	}
	
	return -1;
}

// public void AOT_KOTHSaveTimer()
// {
// 	if (g_bIsKOTH())
// 	{
// 		g_iKOTHBluRestoreTimeleft = g_iKOTHBluTimeleft;
// 		g_iKOTHRedRestoreTimeleft = g_iKOTHRedTimeleft;
// 	}
// }

public void AOT_KOTHHideTimer()
{
	if (g_bIs5CP())
	{
		int iTimer = -1;
		while ((iTimer = FindEntityByClassname(iTimer, "team_round_timer")) != -1)
		{
			SetVariantInt(0);
			AcceptEntityInput(iTimer, "ShowInHUD");
			
			PrintToServer("%s Disabled hud in round timer entity (%i)", LOG_TAG, iTimer);
		}
		
		int iObjectiveResource = TF2_GetObjectiveResource();
		if (iObjectiveResource > MaxClients)
		{
			SetEntProp(iObjectiveResource, Prop_Send, "m_iTimerToShowInHUD", 0);
		}
	}
}

public void AOT_RestoreKOTHTimer()
{
	if (g_bIsKOTH())
	{
		// if (MvM_GetCurrentWave() == 1 || MvM_GetCurrentWave() == MvM_GetTotalWaves() || g_iKOTHBluRestoreTimeleft < 1 || g_iKOTHRedRestoreTimeleft < 1)
		// {
		g_iKOTHBluTimeleft = AOT_KOTHCalculateTime();
		g_iKOTHRedTimeleft = AOT_KOTHCalculateTime();
		// }
		
		// else
		// {
		// 	g_iKOTHBluTimeleft = g_iKOTHBluRestoreTimeleft;
		// 	g_iKOTHRedTimeleft = g_iKOTHRedRestoreTimeleft;
		// }
	}
}

public Action AOT_KothHud(Handle hTimer)
{
	if (g_bIsKOTH() && GameRules_GetRoundState() == RoundState_RoundRunning && !MvM_IsBetweenWaves())
	{
		int iTimeleft = KOTH_CP_UNLOCK_TIME - RoundFloat(GetEngineTime() - g_flKOTHRoundStartTime) + 1;
		if (iTimeleft > 0)
		{
			int iObjectiveResource = TF2_GetObjectiveResource();
			if (iObjectiveResource > MaxClients)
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
			
			return Plugin_Continue;
		}
		
		int iObjectiveResource = TF2_GetObjectiveResource();
		if (iObjectiveResource > MaxClients)
		{
			for (int i = 1; i <= MaxClients; i++)
			{
				if (IsValidClient(i) && !IsFakeClient(i) && Client_NotInScore(i))
				{
					if (g_iKOTHBluTimeleft <= 0)
					{
						SetHudTextParams(0.41, 0.16, 1.1, 75, 75, 255, 255);
						ShowSyncHudText(i, g_hKOTHBlueHud, "OVERTIME");
					}
					
					else
					{
						SetHudTextParams(0.45, 0.16, 1.1, 75, 75, 255, 255);
						ShowSyncHudText(i, g_hKOTHBlueHud, "%02d:%02d", g_iKOTHBluTimeleft / 60, g_iKOTHBluTimeleft % 60);
					}
					
					if (g_iKOTHRedTimeleft <= 0)
					{
						SetHudTextParams(0.50, 0.16, 1.1, 255, 75, 75, 255);
						ShowSyncHudText(i, g_hKOTHRedHud, "OVERTIME");
					}
					
					else
					{
						SetHudTextParams(0.51, 0.16, 1.1, 255, 75, 75, 255);
						ShowSyncHudText(i, g_hKOTHRedHud, "%02d:%02d", g_iKOTHRedTimeleft / 60, g_iKOTHRedTimeleft % 60);
					}
				}
			}
		}
	}
	
	return Plugin_Continue;
}

public Action AOT_KothLogic(Handle hTimer)
{
	if (g_bIsKOTH() && GameRules_GetRoundState() == RoundState_RoundRunning && !MvM_IsBetweenWaves() && !g_bTruce)
	{
		if (g_iKOTHPointOwner == TEAM_ROBOTS)
		{
			g_iKOTHBluTimeleft--;
			if (g_iKOTHBluTimeleft < 1)
			{
				g_iKOTHBluTimeleft = 0;
				if (!g_bKOTHCapping)
					MvM_ForceWaveRestart(TEAM_ROBOTS);
				else if (!g_bKOTHOvertimeBLUAnnounce)
				{
					g_bKOTHOvertimeBLUAnnounce = true;
					EmitSoundToAll(SND_OVERTIME[GetRandomInt(0, sizeof(SND_OVERTIME) - 1)]);
				}
			}
			
			else
			{
				switch (g_iKOTHBluTimeleft)
				{
					case 1: EmitSoundToAll(SND_COUNTDOWN_END_1S);
					case 2: EmitSoundToAll(SND_COUNTDOWN_END_2S);
					case 3: EmitSoundToAll(SND_COUNTDOWN_END_3S);
					case 4: EmitSoundToAll(SND_COUNTDOWN_END_4S);
					case 5:
					{
						ShowGameMessage("You will lose in 5 seconds!", "ico_notify_flag_moving_alt", 5.0);
						EmitSoundToAll(SND_COUNTDOWN_END_5S);
					}
					case 10:
					{
						ShowGameMessage("You will lose in 10 seconds!", "ico_notify_ten_seconds", 5.0);
						EmitSoundToAll(SND_COUNTDOWN_END_10S);
					}
					case 30:
					{
						ShowGameMessage("You will lose in 30 seconds!", "ico_notify_thirty_seconds", 5.0);
						EmitSoundToAll(SND_COUNTDOWN_END_30S);
					}
					case 60:
					{
						ShowGameMessage("You will lose in 60 seconds!", "ico_notify_sixty_seconds", 5.0);
						EmitSoundToAll(SND_COUNTDOWN_END_60S);
					}
				}
			}
		}
		
		else if (g_iKOTHPointOwner == TEAM_HUMANS)
		{
			g_iKOTHRedTimeleft--;
			if (g_iKOTHRedTimeleft < 1)
			{
				g_iKOTHRedTimeleft = 0;
				if (!g_bKOTHCapping)
				{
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
				
				else if (!g_bKOTHOvertimeREDAnnounce)
				{
					g_bKOTHOvertimeREDAnnounce = true;
					EmitSoundToAll(SND_OVERTIME[GetRandomInt(0, sizeof(SND_OVERTIME) - 1)]);
				}
			}
			
			else
			{
				switch (g_iKOTHRedTimeleft)
				{
					case 1: EmitSoundToAll(SND_COUNTDOWN_END_1S);
					case 2: EmitSoundToAll(SND_COUNTDOWN_END_2S);
					case 3: EmitSoundToAll(SND_COUNTDOWN_END_3S);
					case 4: EmitSoundToAll(SND_COUNTDOWN_END_4S);
					case 5:
					{
						ShowGameMessage("5 seconds remaining!", "ico_notify_flag_moving_alt", 5.0);
						EmitSoundToAll(SND_COUNTDOWN_END_5S);
					}
					case 10:
					{
						ShowGameMessage("10 seconds remaining!", "ico_notify_ten_seconds", 5.0);
						EmitSoundToAll(SND_COUNTDOWN_END_10S);
					}
					case 30:
					{
						ShowGameMessage("30 seconds remaining!", "ico_notify_thirty_seconds", 5.0);
						EmitSoundToAll(SND_COUNTDOWN_END_30S);
					}
					case 60:
					{
						ShowGameMessage("60 seconds remaining!", "ico_notify_sixty_seconds", 5.0);
						EmitSoundToAll(SND_COUNTDOWN_END_60S);
						
						char sMap[128];
						GetNextMap(sMap, sizeof(sMap));
						PrintToServer("%s Detecting next map as %s", LOG_TAG, sMap);
						
						if (!IsMapValid(sMap))
						{
							PrintToServer("%s Next map has not been set. Starting vote..", LOG_TAG);
							ServerCommand("sm_mapvote");
						}
					}
				}
			}
		}
	}
	
	return Plugin_Continue;
}

public Action Timer_KOTHUnlockPoints(Handle hTimer)
{
	if (g_bIsKOTH())
	{
		int iCP = AOT_GetCenterCP();
		if (IsValidEntity(iCP))
		{
			SetVariantInt(0);
			AcceptEntityInput(iCP, "SetLocked");
			PrintToServer("%s KOTH point %i has unlocked.", LOG_TAG, iCP);
			
			char sFormat[128];
			Format(sFormat, sizeof(sFormat), "Hold the point for %02d:%02d or eliminate all robots to win", AOT_KOTHCalculateTime() / 60, AOT_KOTHCalculateTime() % 60);
			ShowGameMessage(sFormat, "ico_notify_sixty_seconds", 5.0);
			
			DataPack hDatapack = new DataPack();
			WritePackFloat(hDatapack, 5.0);
			WritePackString(hDatapack, "ico_notify_flag_home_alt");
			WritePackString(hDatapack, "The point will reset every wave");
			CreateTimer(6.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
			
			hDatapack = new DataPack();
			WritePackFloat(hDatapack, 5.0);
			WritePackString(hDatapack, "ico_notify_highfive");
			WritePackString(hDatapack, "Your team will receive a $200 bonus if your timer runs out before the wave ends");
			CreateTimer(11.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
			
			// hDatapack = new DataPack();
			// WritePackFloat(hDatapack, 3.0);
			// WritePackString(hDatapack, "ico_notify_flag_moving_alt");
			// WritePackString(hDatapack, "The enemy timer will increase by 1s for every elimination when they own the point");
			// CreateTimer(11.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
			
			// hDatapack = new DataPack();
			// WritePackFloat(hDatapack, 3.0);
			// WritePackString(hDatapack, "d_purgatory");
			// WritePackString(hDatapack, "Your timer will increase by 10s for every death when you own the point");
			// CreateTimer(16.0, Timer_ShowGameMessage, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
		}
		
		else
			PrintToServer("%s KOTH point %i could not be unlocked.", LOG_TAG, iCP);
	}
}