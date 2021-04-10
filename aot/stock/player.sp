/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

stock bool Client_NotInScore(int iClient)
{
	return !(GetClientButtons(iClient) & IN_SCORE);
}

stock int GetPlayerCount(bool bIgnoreBots = true)
{
	int iCount = 0;
	for (int i = 1; i <= MaxClients; i++)
	{
		if (IsValidClient(i) && (!bIgnoreBots || (bIgnoreBots && !IsFakeClient(i))) && GetClientTeam(i) != 1)
			iCount++;
	}
	
	return iCount;
}

stock int GetAlivePlayerCount()
{
	int iCount = 0;
	for (int i = 1; i <= MaxClients; i++)
	{
		if (IsValidClient(i) && !IsFakeClient(i) && IsPlayerAlive(i) && GetClientTeam(i) == TEAM_HUMANS)
			iCount++;
	}
	
	return iCount;
}

stock int GetRandomAlivePlayer(bool bSpawnCheck = false)
{
	int[] iClients = new int[MaxClients+1]; int iCount;
	for (int i = 1; i <= MaxClients; i++)
		if (IsValidClient(i) && !IsFakeClient(i) && IsPlayerAlive(i) && GetClientTeam(i) == TEAM_HUMANS && (!bSpawnCheck || bSpawnCheck && !g_bInSpawn[i]))
			iClients[iCount++] = i;
	return (iCount == 0) ? -1 : iClients[GetRandomInt(0, iCount-1)];
}

stock bool IsValidClient(int iClient, bool bReplay = true)
{
	if (iClient <= 0 || iClient > MaxClients || !IsClientInGame(iClient))
		return false;
	if (bReplay && (IsClientSourceTV(iClient) || IsClientReplay(iClient)))
		return false;
	return true;
}