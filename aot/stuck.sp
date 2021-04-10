/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Action Command_ReloadStuck(int iClient, int iArgs)
{
	if (AOT_GetStuckConfig())
		CReplyToCommand(iClient, "%s Succesfully reloaded stuck config.", CHAT_TAG);
	else
		CReplyToCommand(iClient, "%s Failed to fetch stuck config.", CHAT_TAG);
		
	return Plugin_Handled;
}

public bool AOT_GetStuckConfig()
{
	char sGamemodeType[32];
	g_flStuck[0] = 0.0;
	g_flStuck[1] = 0.0;
	g_flStuck[2] = 0.0;
	
	if (g_bIsPL())
		Format(sGamemodeType, sizeof(sGamemodeType), "PL");
	else if (g_bIs5CP())
		Format(sGamemodeType, sizeof(sGamemodeType), "5CP");
	else if (g_bIsAD())
		Format(sGamemodeType, sizeof(sGamemodeType), "AD");
	else if (g_bIsCTF())
		Format(sGamemodeType, sizeof(sGamemodeType), "CTF");
	else if (g_bIsKOTH())
		Format(sGamemodeType, sizeof(sGamemodeType), "KOTH");
	else
		return false;
		
	static char sMapConfigPath[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, sMapConfigPath, sizeof(sMapConfigPath), "configs/aot/stuck.cfg");
	
	if (!FileExists(sMapConfigPath))
	{
		LogError("Failed to locate stuck config %s!", sMapConfigPath);
		return false;
	}
	
	Handle hStuckConfig = CreateKeyValues("Stuck");
	if (!FileToKeyValues(hStuckConfig, sMapConfigPath))
	{
		LogError("Incorrect stuck config structure %s!", sMapConfigPath);
		return false;
	}
	
	char sMapName[128];
	GetCurrentMap(sMapName, sizeof(sMapName));
	
	if (KvJumpToKey(hStuckConfig, sGamemodeType))
	{
		if (KvJumpToKey(hStuckConfig, sMapName))
		{
			if (!KvGotoFirstSubKey(hStuckConfig, false))
			{
				LogError("No %s stuck position found for %s!", sGamemodeType, sMapName);
				CloseHandle(hStuckConfig);
				return false;
			}
			
			else
			{
				PrintToServer("%s Found stuck position for %s", LOG_TAG, sMapName);
				do
				{
					char sStuckPos[16];
					KvGetString(hStuckConfig, NULL_STRING, sStuckPos, sizeof(sStuckPos));
						
					char sExploded[3][64];
					ExplodeString(sStuckPos, " ", sExploded, 3, 64);
					
					g_flStuck[0] = StringToFloat(sExploded[0]);
					g_flStuck[1] = StringToFloat(sExploded[1]);
					g_flStuck[2] = StringToFloat(sExploded[2]);
				} while (KvGotoNextKey(hStuckConfig, false));
			}
			
			KvGoBack(hStuckConfig);
		}
		
		else
		{
			LogError("No stuck configs were found for %s.", sMapName);
			CloseHandle(hStuckConfig);
			return false;
		}
		
		KvGoBack(hStuckConfig);
		KvRewind(hStuckConfig);
		CloseHandle(hStuckConfig);
		return true;
	}
	
	else
	{
		LogError("No stuck configs were found for %s.", sGamemodeType);
		CloseHandle(hStuckConfig);
	}
	
	return false;
}