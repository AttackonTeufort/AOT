/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

stock bool Client_IsNearDispenser(int iClient)
{
	float flClientPos[3];
	GetClientAbsOrigin(iClient, flClientPos);
	
	int iEntity = -1;
	while ((iEntity = FindEntityByClassname(iEntity, "obj_dispenser")) != -1)
	{
		if (GetClientTeam(iClient) != GetEntProp(iEntity, Prop_Send, "m_iTeamNum"))
			continue;
			
		float flObjPos[3];
		GetEntPropVector(iEntity, Prop_Data, "m_vecOrigin", flObjPos);
		
		if (GetVectorDistance(flClientPos, flObjPos) <= 100.0)
			return true;
	}
	
	return false;
}

stock void StopTheSound(char[] sSound)
{
	if (StrEqual(sSound, ""))
		EmitSoundToAll("vo/null.mp3", _, _, _, SND_STOPLOOPING, _, _, _, _, _, _, _);
	else
		EmitSoundToAll(sSound, _, _, _, SND_STOPLOOPING, _, _, _, _, _, _, _);
}

stock void FindNearestGround(int iEntity)
{
	float flPos[3];
	GetEntPropVector(iEntity, Prop_Send, "m_vecOrigin", flPos);
	
	float flArea[3]
	flArea[0] = flPos[0];
	flArea[1] = flPos[1];
	flArea[2] = -900000000000000.0
	
	Handle hTrace = TR_TraceRayFilterEx(flPos, flArea, MASK_SHOT, RayType_EndPoint, FilterSCP, iEntity);
	if (TR_DidHit(hTrace))
	{
		float flEndPos[3];
		TR_GetEndPosition(flEndPos, hTrace);
		
		float flFinalPos[3];
		flFinalPos[0] = flPos[0];
		flFinalPos[1] = flPos[1];
		flFinalPos[2] = flEndPos[2];
		
		TeleportEntity(iEntity, flFinalPos, NULL_VECTOR, NULL_VECTOR)
	}
	
	CloseHandle(hTrace);
}

public bool FilterSCP(int iEntity, int iContentsMask, any data)
{
	if (iEntity == data)
		return false;
		
	return true;
}

stock bool TraceFilterSelf(int iEntity, int iContentsMask, any iSelf)
{
	if (iEntity == iSelf || iEntity > MaxClients || (iEntity >= 1 && iEntity <= MaxClients))
		return false;
		
	return true;
}