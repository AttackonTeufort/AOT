/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Action Command_ReloadPoints(int iClient, int iArgs)
{
	if (AOT_GetPointConfig())
		CReplyToCommand(iClient, "%s Succesfully reloaded control point config.", CHAT_TAG);
	else
		CReplyToCommand(iClient, "%s Failed to fetch control point config.", CHAT_TAG);
		
	return Plugin_Handled;
}

public bool AOT_GetPointConfig()
{
	char sGamemodeType[32];
	for (int i = 0; i <= MAX_POINTS; i++)
	{
		g_flPoints[i][0] = 0.0;
		g_flPoints[i][1] = 0.0;
		g_flPoints[i][2] = 0.0;
		g_sPayloadTargets[i] = "";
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
	BuildPath(Path_SM, sMapConfigPath, sizeof(sMapConfigPath), "configs/aot/points.cfg");
	
	if (!FileExists(sMapConfigPath))
	{
		LogError("Failed to locate control point config %s!", sMapConfigPath);
		return false;
	}
	
	Handle hPointsConfig = CreateKeyValues("Points");
	if (!FileToKeyValues(hPointsConfig, sMapConfigPath))
	{
		LogError("Incorrect control point config structure %s!", sMapConfigPath);
		return false;
	}
	
	char sMapName[128];
	GetCurrentMap(sMapName, sizeof(sMapName));
	
	if (KvJumpToKey(hPointsConfig, sGamemodeType))
	{
		if (KvJumpToKey(hPointsConfig, sMapName))
		{
			if (!KvGotoFirstSubKey(hPointsConfig, false))
			{
				LogError("No %s control points found for %s!", sGamemodeType, sMapName);
				CloseHandle(hPointsConfig);
				return false;
			}
			
			else
			{
				PrintToServer("%s Found control points for %s", LOG_TAG, sMapName);
				do
				{
					char sPointId[16];
					KvGetSectionName(hPointsConfig, sPointId, sizeof(sPointId));
					
					if (!StrEqual(sPointId, "stages"))
					{
						int iIndex = StringToInt(sPointId);
						if (iIndex <= MAX_POINTS)
						{
							char sValue[64];
							KvGetString(hPointsConfig, NULL_STRING, sValue, sizeof(sValue));
							
							if (!StrEqual(sGamemodeType, "PL"))
							{
								PrintToServer("	- Point Index %i: %s", iIndex, sValue);
								
								char sExploded[3][64];
								ExplodeString(sValue, " ", sExploded, 3, 64);
								
								g_flPoints[iIndex][0] = StringToFloat(sExploded[0]);
								g_flPoints[iIndex][1] = StringToFloat(sExploded[1]);
								g_flPoints[iIndex][2] = StringToFloat(sExploded[2]);
							}
							
							else
							{
								PrintToServer("	- Stage %i Payload Targetname: %s", iIndex, sValue);
								Format(g_sPayloadTargets[iIndex], sizeof(g_sPayloadTargets), sValue);
							}
						}
					}
					
					else
					{
						char sTotalStages[64];
						KvGetString(hPointsConfig, NULL_STRING, sTotalStages, sizeof(sTotalStages));
						PrintToServer("	- Total Map Stages: %s", sTotalStages);
						
						g_iTotalStages = StringToInt(sTotalStages);
					}
				} while (KvGotoNextKey(hPointsConfig, false));
			}
			
			KvGoBack(hPointsConfig);
		}
		
		else
		{
			LogError("No control point configs were found for %s.", sMapName);
			CloseHandle(hPointsConfig);
			return false;
		}
		
		KvGoBack(hPointsConfig);
		KvRewind(hPointsConfig);
		CloseHandle(hPointsConfig);
		return true;
	}
	
	else
	{
		LogError("No control point configs were found for %s.", sGamemodeType);
		CloseHandle(hPointsConfig);
	}
	
	return false;
}