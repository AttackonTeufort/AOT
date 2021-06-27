/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public void AOT_ResetCPIconPositions()
{
	int iObjectiveResource = TF2_GetObjectiveResource();
	if (iObjectiveResource > MaxClients)
	{
		if (g_bIs5CP() || g_bIsAD() || g_bIsKOTH())
			SetEntPropFloat(iObjectiveResource, Prop_Send, "m_flCustomPositionX", -1.0);
	}
}

public void AOT_TeleportBombToRandomPlayer()
{
	int iRandPlayer = GetRandomAlivePlayer();
	if (IsValidClient(iRandPlayer) && IsValidEntity(g_iFlag))
	{
		float vPlayerPos[3];
		GetEntPropVector(iRandPlayer, Prop_Send, "m_vecOrigin", vPlayerPos);
		
		TeleportEntity(g_iFlag, vPlayerPos, NULL_VECTOR, NULL_VECTOR);
	}
}

public void AOT_TeleportZoneToRandomPlayer()
{
	int iRandPlayer = GetRandomAlivePlayer();
	if (IsValidClient(iRandPlayer) && IsValidEntity(g_iZone))
	{
		float vPlayerPos[3];
		GetEntPropVector(iRandPlayer, Prop_Send, "m_vecOrigin", vPlayerPos);
		
		TeleportEntity(g_iZone, vPlayerPos, NULL_VECTOR, NULL_VECTOR);
	}
}

public void TeleportCurrencyToRandomPlayer(int iCurrency)
{
	int iRandPlayer = GetRandomAlivePlayer();
	if (IsValidClient(iRandPlayer) && IsValidEntity(iCurrency))
	{
		float vPlayerPos[3];
		GetEntPropVector(iRandPlayer, Prop_Send, "m_vecOrigin", vPlayerPos);
		
		TeleportEntity(iCurrency, vPlayerPos, NULL_VECTOR, NULL_VECTOR);
	}
}

public void AOT_StunRobots(float flTime)
{
	for (int iClient = 1; iClient < MaxClients; iClient++)
	{
		if (IsValidClient(iClient) && IsFakeClient(iClient))
		{
			TF2_AddCondition(iClient, TFCond_MVMBotRadiowave, flTime);
		}
	}
	
	Handle hDatapack;
	EmitSoundToAll(SND_STUN);
	
	hDatapack = new DataPack();
	WritePackString(hDatapack, SND_STUN);
	CreateTimer(flTime, Timer_StopSound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
	
	hDatapack = new DataPack();
	WritePackString(hDatapack, SND_WHISTLE);
	CreateTimer(flTime + 0.3, Timer_PlaySound, hDatapack, TIMER_FLAG_NO_MAPCHANGE);
	
	int iPop = -1;
	bool bChanged = false;
	
	while ((iPop = FindEntityByClassname(iPop, "point_populator_interface")) != -1)
	{
		bChanged = true;
		AcceptEntityInput(iPop, "PauseBotSpawning");
	}
	
	if (!bChanged)
	{
		iPop = CreateEntityByName("point_populator_interface");
		AcceptEntityInput(iPop, "PauseBotSpawning");
	}
	
	CreateTimer(flTime, Timer_UnpauseBotSpawns, _, TIMER_FLAG_NO_MAPCHANGE);
}

public Action Timer_UnpauseBotSpawns(Handle hTimer)
{
	int iPop = -1;
	while ((iPop = FindEntityByClassname(iPop, "point_populator_interface")) != -1)
	{
		AcceptEntityInput(iPop, "UnpauseBotSpawning");
	}
}

public Action Timer_StripperFailCheck(Handle hTimer)
{
	if (g_iBotsTanksSpawned == 0)
	{
		CPrintToChatAll("{red}Oh no! Bots have failed to spawn due to an error. The map will reload in 5 seconds..");
		CreateTimer(5.0, Timer_RestartMap, _, TIMER_FLAG_NO_MAPCHANGE);
	}
}

public Action Timer_RestartMap(Handle hTimer)
{
	// char sMap[256];
	// GetCurrentMap(sMap, sizeof(sMap));
	
	// ForceChangeLevel(sMap, "");
	ServerCommand("mp_restartgame 1");
}

public void AOT_StartWaveMusic()
{
	char sRandom[PLATFORM_MAX_PATH];
	Format(sRandom, sizeof(sRandom), SND_WAVE[GetRandomInt(0, sizeof(SND_WAVE) - 1)]);
	
	EmitSoundToAll(sRandom);
	g_sWaveMusic = sRandom;
}

public void AOT_StopWaveMusic()
{
	StopTheSound(g_sWaveMusic);
	StopTheSound(SND_STUN);
}

void ShowGameMessage(const char[] sMessage, const char[] sIcon = "hud_taunt_hint", float flTime = 5.0, int iDisplayToTeam = 0, int iTeamColor = 0)
{
	int iMsg = CreateEntityByName("game_text_tf");
	if (iMsg > MaxClients)
	{
		DispatchKeyValue(iMsg, "message", sMessage);
		switch (iDisplayToTeam)
		{
			case 2: DispatchKeyValue(iMsg, "display_to_team", "2");
			case 3: DispatchKeyValue(iMsg, "display_to_team", "3");
			default: DispatchKeyValue(iMsg, "display_to_team", "0");
		}
		
		switch (iTeamColor)
		{
			case 2: DispatchKeyValue(iMsg, "background", "2");
			case 3: DispatchKeyValue(iMsg, "background", "3");
			default: DispatchKeyValue(iMsg, "background", "0");
		}
		
		DispatchKeyValue(iMsg, "icon", sIcon);
		DispatchSpawn(iMsg);
		
		AcceptEntityInput(iMsg, "Display");
		
		SetEntPropFloat(iMsg, Prop_Data, "m_flAnimTime", GetEngineTime() + flTime);
		CreateTimer(0.5, Timer_ShowGameMessageDelay, EntIndexToEntRef(iMsg), TIMER_FLAG_NO_MAPCHANGE|TIMER_REPEAT);
	}
}

public Action Timer_ShowGameMessageDelay(Handle hTimer, int iRef)
{
	int iMsg = EntRefToEntIndex(iRef);
	if (iMsg > MaxClients)
	{
		if (GetEngineTime() > GetEntPropFloat(iMsg, Prop_Data, "m_flAnimTime"))
		{
			AcceptEntityInput(iMsg, "Kill");
			return Plugin_Stop;
		}
		
		AcceptEntityInput(iMsg, "Display");
		return Plugin_Continue;
	}
	
	return Plugin_Stop;
}

public Action Timer_ShowGameMessage(Handle hTimer, Handle hDatapack)
{
	if (hDatapack != INVALID_HANDLE)
	{
		char
			sIcon[128],
			sMessage[128];
			
		ResetPack(hDatapack);
		float flTime = ReadPackFloat(hDatapack);
		ReadPackString(hDatapack, sIcon, sizeof(sIcon));
		ReadPackString(hDatapack, sMessage, sizeof(sMessage));
		
		ShowGameMessage(sMessage, sIcon, flTime);
	}
}

public Action Timer_PlaySound(Handle hTimer, Handle hDatapack)
{
	if (!MvM_IsBetweenWaves())
	{
		if (hDatapack != INVALID_HANDLE)
		{
			ResetPack(hDatapack);
			
			char sSound[128];
			ReadPackString(hDatapack, sSound, sizeof(sSound));
			EmitSoundToAll(sSound);
		}
	}
	
	return Plugin_Stop;
}

public Action Timer_StopSound(Handle hTimer, Handle hDatapack)
{
	if (hDatapack != INVALID_HANDLE)
	{
		ResetPack(hDatapack);
		
		char sSound[128];
		ReadPackString(hDatapack, sSound, sizeof(sSound));
		StopTheSound(sSound);
	}
	
	return Plugin_Stop;
}

public Action AOT_UpgradeMusic(Handle hTimer)
{
	int iProp = -1;
	// char sModel[PLATFORM_MAX_PATH];
	
	while ((iProp = FindEntityByClassname(iProp, "func_respawnroom")) != -1)
	{
		// GetEntPropString(iProp, Prop_Data, "m_ModelName", sModel, sizeof(sModel));
		// if (StrContains(sModel, "resupply_locker.mdl") != -1 || StrContains(sModel, "medieval_resupply.mdl") != -1)
		// {
		EmitSoundToAll(SND_UPGRADESTATION, iProp);
		// }
	}
}

public Action AOT_RandomVoiceline(Handle hTimer)
{
	if (!MvM_IsBetweenWaves())
	{
		int iRandPlayer = GetRandomAlivePlayer();
		if (IsValidClient(iRandPlayer))
		{
			switch (TF2_GetPlayerClass(iRandPlayer))
			{
				case TFClass_Engineer: 	EmitSoundToAll(SND_COLLECTCREDITS_VO_ENGINEER[GetRandomInt(0, sizeof(SND_COLLECTCREDITS_VO_ENGINEER) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
				case TFClass_Heavy: 	EmitSoundToAll(SND_COLLECTCREDITS_VO_HEAVY[GetRandomInt(0, sizeof(SND_COLLECTCREDITS_VO_HEAVY) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
				case TFClass_Medic: 	EmitSoundToAll(SND_COLLECTCREDITS_VO_MEDIC[GetRandomInt(0, sizeof(SND_COLLECTCREDITS_VO_MEDIC) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
				case TFClass_Soldier: 	EmitSoundToAll(SND_COLLECTCREDITS_VO_SOLDIER[GetRandomInt(0, sizeof(SND_COLLECTCREDITS_VO_SOLDIER) - 1)], iRandPlayer, SNDCHAN_VOICE, _, _, 1.0, 100);
			}
		}
	}
}

public void AOT_SavePointSkins()
{
	int iProp = -1;
	char sModel[PLATFORM_MAX_PATH];
	
	while ((iProp = FindEntityByClassname(iProp, "prop_dynamic")) != -1)
	{
		GetEntPropString(iProp, Prop_Data, "m_ModelName", sModel, sizeof(sModel));
		if (StrContains(sModel, "models/props_gameplay/cap_point_base.mdl") != -1)
		{
			g_iPointSkin[iProp] = GetEntProp(iProp, Prop_Data, "m_nSkin");
			PrintToServer("%s Saved point %i skin (%i).", LOG_TAG, iProp, g_iPointSkin[iProp]);
		}
	}
}

public Action AOT_RestorePointSkins(Handle hTimer)
{
	int iProp = -1;
	char sModel[PLATFORM_MAX_PATH];
	
	while ((iProp = FindEntityByClassname(iProp, "prop_dynamic")) != -1)
	{
		GetEntPropString(iProp, Prop_Data, "m_ModelName", sModel, sizeof(sModel));
		if (StrContains(sModel, "models/props_gameplay/cap_point_base.mdl") != -1)
		{
			if (g_iPointSkin[iProp] != -1)
			{
				SetEntProp(iProp, Prop_Data, "m_nSkin", g_iPointSkin[iProp]);
				PrintToServer("%s Restored point %i skin (%i).", LOG_TAG, iProp, g_iPointSkin[iProp]);
			}
		}
	}
}