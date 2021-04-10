/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Action Command_ReloadBosses(int iClient, int iArgs)
{
	if (AOT_GetBossConfig())
		CReplyToCommand(iClient, "%s Succesfully reloaded boss config.", CHAT_TAG);
	else
		CReplyToCommand(iClient, "%s Failed to fetch boss config.", CHAT_TAG);
		
	return Plugin_Handled;
}

public bool AOT_GetBossConfig()
{
	char sGamemodeType[32];
	
	g_bBoss.sType = "";
	g_bBoss.iSpawnCP = -1;
	g_bBoss.flSpawnIntervalMin = -1.0;
	g_bBoss.flSpawnIntervalMax = -1.0;
	
	if (g_bIsKOTH())
		Format(sGamemodeType, sizeof(sGamemodeType), "KOTH");
	else if (g_bIsAD())
		Format(sGamemodeType, sizeof(sGamemodeType), "AD");
	else
		return false;
		
	static char sMapConfigPath[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, sMapConfigPath, sizeof(sMapConfigPath), "configs/aot/bosses.cfg");
	
	if (!FileExists(sMapConfigPath))
	{
		LogError("Failed to locate boss config %s!", sMapConfigPath);
		return false;
	}
	
	Handle hBossesConfig = CreateKeyValues("Bosses");
	if (!FileToKeyValues(hBossesConfig, sMapConfigPath))
	{
		LogError("Incorrect boss config structure %s!", sMapConfigPath);
		return false;
	}
	
	char sMapName[128];
	GetCurrentMap(sMapName, sizeof(sMapName));
	
	if (KvJumpToKey(hBossesConfig, sGamemodeType))
	{
		if (KvJumpToKey(hBossesConfig, sMapName))
		{
			PrintToServer("%s Found bosses for %s", LOG_TAG, sMapName);
			do
			{
				char sValue[32];
				KvGetString(hBossesConfig, "boss_type", sValue, sizeof(sValue), "");
				Format(g_bBoss.sType, sizeof(g_bBoss.sType), "%s", sValue);
				
				KvGetString(hBossesConfig, "spawncp_index", sValue, sizeof(sValue), "");
				g_bBoss.iSpawnCP = AOT_FindCPByIndex(StringToInt(sValue));
				
				KvGetString(hBossesConfig, "interval_min", sValue, sizeof(sValue), "");
				g_bBoss.flSpawnIntervalMin = StringToFloat(sValue);
				
				KvGetString(hBossesConfig, "interval_max", sValue, sizeof(sValue), "");
				g_bBoss.flSpawnIntervalMax = StringToFloat(sValue);
				
				PrintToServer("%s Boss: %s at Point %i | Interval %.0f min - %.0f min", LOG_TAG, g_bBoss.sType, g_bBoss. iSpawnCP, g_bBoss.flSpawnIntervalMin, g_bBoss.flSpawnIntervalMax);
			} while (KvGotoNextKey(hBossesConfig, false));
		}
		
		else
		{
			LogError("No boss configs were found for %s.", sMapName);
			CloseHandle(hBossesConfig);
			return false;
		}
		
		KvGoBack(hBossesConfig);
		KvRewind(hBossesConfig);
		CloseHandle(hBossesConfig);
		return true;
	}
	
	else
	{
		LogError("No boss configs were found for %s.", sGamemodeType);
		CloseHandle(hBossesConfig);
	}
	
	return false;
}

public Action Timer_SpawnBoss(Handle hTimer)
{
	// if (g_bBoss.iSpawnCP > -1 && !MvM_IsBetweenWaves())
	// {
	// 	AOT_SpawnBoss();
	// }
	
	// else if (MvM_IsBetweenWaves())
	// {
	// 	CreateTimer(20.0, Timer_SpawnBoss, _, TIMER_FLAG_NO_MAPCHANGE);
	// }
}

public Action Command_SpawnBoss(int iClient, int iArgs)
{
	AOT_SpawnBoss();
	CPrintToChat(iClient, "%s Attempting to spawn boss.. Check the error logs if no bosses spawned.", CHAT_TAG);
	
	return Plugin_Handled;
}

stock void AOT_SpawnBoss()
{
	if (g_bBoss.iSpawnCP > -1 && !StrEqual(g_bBoss.sType, "") && !MvM_IsBetweenWaves())
	{
		int iPoint = g_bBoss.iSpawnCP;
		if (IsValidEntity(iPoint))
		{
			int iBoss = CreateEntityByName(g_bBoss.sType);
			if (IsValidEntity(iBoss))
			{
				float flPos[3];
				GetEntPropVector(iPoint, Prop_Send, "m_vecOrigin", flPos);
				
				DispatchKeyValueVector(iBoss, "origin", flPos);
				TeleportEntity(iBoss, flPos, NULL_VECTOR, NULL_VECTOR);
				
				int iHealth = GetPlayerCount(false) * BOSSHEALTH_PERPLAYER;
				SetEntProp(iBoss, Prop_Data, "m_iHealth", iHealth);
				SetEntProp(iBoss, Prop_Data, "m_iMaxHealth", iHealth);
				SetEntProp(iBoss, Prop_Data, "m_iTeamNum", (StrEqual(g_bBoss.sType, "eyeball_boss")) ? 5 : 0);
				
				AOT_KOTHSetTruce();
				PrintToServer("%s Created %s at control point (%i)", LOG_TAG, g_bBoss.sType, g_bBoss.iSpawnCP);
			}
		}
		
		else
			LogError("%s Invalid boss spawn cp index.", LOG_TAG);
	}
	
	else if (MvM_IsBetweenWaves())
	{
		LogError("%s Cannot spawn bosses between waves.", LOG_TAG);
	}
}

public Action Event_BossSpawned(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	AOT_KOTHSetTruce();
}

public Action Event_BossKilled(Handle hEvent, const char[] sEventName, bool bDontBroadcast)
{
	g_bTruce = false;
	if (g_bIsKOTH())
		AOT_KOTHResetPoint();
}

public void AOT_KOTHSetTruce()
{
	g_bTruce = true;
	if (g_bIsKOTH())
		AOT_KOTHResetPoint();
}