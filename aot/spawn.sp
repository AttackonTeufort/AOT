/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Action Command_ReloadSpawns(int iClient, int iArgs)
{
	if (AOT_GetSpawnConfig())
		CReplyToCommand(iClient, "%s Succesfully reloaded spawn config.", CHAT_TAG);
	else
		CReplyToCommand(iClient, "%s Failed to fetch spawn config.", CHAT_TAG);
		
	return Plugin_Handled;
}

public bool AOT_GetSpawnConfig()
{
	char sGamemodeType[32];
	for (int i = 0; i <= MAX_SPAWNS; i++)
	{
		g_flSpawns[i][0] = 0.0;
		g_flSpawns[i][1] = 0.0;
		g_flSpawns[i][2] = 0.0;
	}
	
	if (g_bIsPL())
		Format(sGamemodeType, sizeof(sGamemodeType), "PL");
	else if (g_bIs5CP())
		Format(sGamemodeType, sizeof(sGamemodeType), "5CP");
	else if (g_bIsAD())
		Format(sGamemodeType, sizeof(sGamemodeType), "AD");
	else
		return false;
		
	static char sMapConfigPath[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, sMapConfigPath, sizeof(sMapConfigPath), "configs/aot/spawns.cfg");
	
	if (!FileExists(sMapConfigPath))
	{
		LogError("Failed to locate spawn config %s!", sMapConfigPath);
		return false;
	}
	
	Handle hSpawnsConfig = CreateKeyValues("Spawns");
	if (!FileToKeyValues(hSpawnsConfig, sMapConfigPath))
	{
		LogError("Incorrect spawn config structure %s!", sMapConfigPath);
		return false;
	}
	
	char sMapName[128];
	GetCurrentMap(sMapName, sizeof(sMapName));
	
	if (KvJumpToKey(hSpawnsConfig, sGamemodeType))
	{
		if (KvJumpToKey(hSpawnsConfig, sMapName))
		{
			if (!KvGotoFirstSubKey(hSpawnsConfig, false))
			{
				LogError("No %s spawns found for %s!", sGamemodeType, sMapName);
				CloseHandle(hSpawnsConfig);
				return false;
			}
			
			else
			{
				PrintToServer("%s Found spawns for %s", LOG_TAG, sMapName);
				do
				{
					char sSpawnId[16];
					KvGetSectionName(hSpawnsConfig, sSpawnId, sizeof(sSpawnId));
					
					int iSpawnId = StringToInt(sSpawnId);
					if (iSpawnId <= MAX_SPAWNS)
					{
						char sSpawnPos[64];
						KvGetString(hSpawnsConfig, NULL_STRING, sSpawnPos, sizeof(sSpawnPos));
						PrintToServer("	- Point %i: %s", iSpawnId, sSpawnPos);
						
						char sExploded[3][64];
						ExplodeString(sSpawnPos, " ", sExploded, 3, 64);
						
						g_flSpawns[iSpawnId][0] = StringToFloat(sExploded[0]);
						g_flSpawns[iSpawnId][1] = StringToFloat(sExploded[1]);
						g_flSpawns[iSpawnId][2] = StringToFloat(sExploded[2]);
					}
				} while (KvGotoNextKey(hSpawnsConfig, false));
			}
			
			KvGoBack(hSpawnsConfig);
		}
		
		else
		{
			LogError("No spawn configs were found for %s.", sMapName);
			CloseHandle(hSpawnsConfig);
			return false;
		}
		
		KvGoBack(hSpawnsConfig);
		KvRewind(hSpawnsConfig);
		CloseHandle(hSpawnsConfig);
		return true;
	}
	
	else
	{
		LogError("No spawn configs were found for %s.", sGamemodeType);
		CloseHandle(hSpawnsConfig);
	}
	
	return false;
}

public Action OnLevelInit(const char[] mapName, char mapEntities[2097152])
{
	// AOT_CreateDecoySpawns();
}

// public void AOT_CreateDecoySpawns()
// {
// 	int iSpawn = -1;
// 	while ((iSpawn = FindEntityByClassname(iSpawn, "info_player_teamspawn")) != -1)
// 	{
// 		char sName[256];
// 		GetEntPropString(iSpawn, Prop_Data, "m_iName", sName, sizeof(sName));
		
// 		if (!StrEqual(sName, "spawnbot"))
// 		{
// 			PrintToServer("Renamed %s (%i) to spawnbot", sName, iSpawn);
// 			SetEntPropString(iSpawn, Prop_Data, "m_iName", "spawnbot");
			
// 			int iNewSpawn = CreateEntityByName("info_player_teamspawn");
// 			if (IsValidEntity(iNewSpawn))
// 			{
// 				DispatchKeyValue(iNewSpawn, "targetname", "spawnbot");
// 				DispatchKeyValue(iNewSpawn, "teamnum", "3");
// 				// SetEntityModel(iNewSpawn, MDL_ROBOTHOLOGRAM);
				
// 				DispatchSpawn(iNewSpawn);
// 				ActivateEntity(iNewSpawn);
				
// 				AcceptEntityInput(iNewSpawn, "Enable");
				
// 				float flPos[3];
// 				GetEntPropVector(iSpawn, Prop_Send, "m_vecOrigin", flPos);
				
// 				TeleportEntity(iNewSpawn, flPos, NULL_VECTOR, NULL_VECTOR);
// 				PrintToServer("Created decoy spawn (%i): spawnbot", iNewSpawn);
// 			}
			
// 			else
// 				LogError("Could not create info_player_teamspawn.");
// 		}
// 	}
// }