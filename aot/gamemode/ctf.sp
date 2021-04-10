/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Action AOT_CTFBombWarning(Handle hTimer)
{
	if (g_bIsCTF())
	{
		if (IsValidClient(g_iCTFCarrier) && IsFakeClient(g_iCTFCarrier))
		{
			float vCarrierPos[3];
			GetEntPropVector(g_iCTFCarrier, Prop_Send, "m_vecOrigin", vCarrierPos);
			
			if (GetVectorDistance(vCarrierPos, g_vCTFRedFlagPos) / 50.0 <= 30.0)
			{
				EmitSoundToAll(SND_BOMB_NEAR_CAP);
				EmitSoundToAll(SND_BOMB_NEAR_CAP_VO[GetRandomInt(0, sizeof(SND_BOMB_NEAR_CAP_VO) - 1)]);
			}
		}
		
		return Plugin_Continue;
	}
	
	return Plugin_Stop;
}

public int AOT_CTFCalculateResetTime()
{
	if (g_bIsCTF())
	{
		char sMission[PLATFORM_MAX_PATH];
		Format(sMission, sizeof(sMission), MvM_GetMissionName());
		
		if (StrContains(sMission, "_666_") != -1)
			return CTF_666_RESETTIME;
		else if (StrContains(sMission, "_exp_") != -1)
			return CTF_EXP_RESETTIME;
		else if (StrContains(sMission, "_adv_") != -1)
			return CTF_ADV_RESETTIME;
		else
			return CTF_INT_RESETTIME;
	}
	
	return -1;
}

public Action AOT_CTFLogic(Handle hTimer)
{
	if (g_bIsCTF())
	{
		if (!IsValidClient(g_iCTFCarrier) && g_flCTFLastDroppedTime > 0 && GetEngineTime() - g_flCTFLastDroppedTime >= AOT_CTFCalculateResetTime())
		{
			int iFlag = -1;
			while ((iFlag = FindEntityByClassname(iFlag, "item_teamflag")) != -1)
			{
				TeleportEntity(iFlag, g_vCTFBlueFlagPos, NULL_VECTOR, NULL_VECTOR);
				ShowGameMessage("The bomb has returned to our base", "ico_notify_flag_home_alt", 5.0);
			}
			
			g_bCTFDroppedBomb = false;
		}
	}
	
	return Plugin_Continue;
}