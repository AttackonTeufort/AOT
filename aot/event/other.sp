/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Action Event_RestartTimer(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iTime = GetEventInt(hEvent, "time");
	if (iTime == 3)
	{
		char sAudio[PLATFORM_MAX_PATH];
		Format(sAudio, sizeof(sAudio), SND_COUNTDOWN[GetRandomInt(0, sizeof(SND_COUNTDOWN)) - 1]);
		
		EmitSoundToAll(sAudio);
		EmitSoundToAll(sAudio);
		EmitSoundToAll(sAudio);
	}
	
	return Plugin_Continue;
}

public void TF2_OnConditionRemoved(int iClient, TFCond iCondition)
{
	if (IsValidClient(iClient) && IsFakeClient(iClient) && IsPlayerAlive(iClient))
	{
		if (iCondition == TFCond_MVMBotRadiowave)
		{
			TF2_AddCondition(iClient, TFCond_CritRuneTemp, 5.0);
		}
	}
}

public int TF2Items_OnGiveNamedItem_Post(int iClient, char[] sClassname, int iIndex, int iLevel, int iQuality, int iEntity)
{
	if (IsFakeClient(iClient))
	{
		char sName[64];
		GetClientName(iClient, sName, sizeof(sName));
		
		if (StrContains(sName, "Super") != -1 && TF2_GetPlayerClass(iClient) == TFClass_Scout)
		{
			PrintToServer("%s %s was given 5X cap rate.", LOG_TAG, sName);
			TF2Attrib_SetByName(iClient, "increase player capture value", 3.0);
		}
	}
}