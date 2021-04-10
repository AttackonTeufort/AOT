/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public void AOT_OpenDoors()
{
	int iDoor = -1;
	while ((iDoor = FindEntityByClassname(iDoor, "func_door")) != -1)
	{
		AcceptEntityInput(iDoor, "Open");
		AcceptEntityInput(iDoor, "Unlock");
	}
}

public void AOT_UpdateHolograms()
{
	// if (g_bIsPL())
	// {
	// 	int iCP = -1;
	// 	while ((iCP = FindEntityByClassname(iCP, "team_control_point")) != -1)
	// 	{
	// 		SetEntityModel(iCP, MDL_ROBOTHOLOGRAM);
	// 	}
	// }
}

stock void AOT_CreateCaptureZone(int iParent = -1, float flPos[3] = { 0.0, 0.0, 0.0 })
{
	g_iZone = CreateEntityByName("func_capturezone");
	if (IsValidEntity(g_iZone))
	{
		DispatchKeyValue(g_iZone, "StartDisabled", "0");
		
		char sTeam[8];
		Format(sTeam, sizeof(sTeam), "%i", 3);
		DispatchKeyValue(g_iZone, "TeamNum", sTeam);
		// DispatchKeyValue(g_iZone, "spawnflags", sTeam);
		DispatchKeyValue(g_iZone, "targetname", "blue_capturezone");
		DispatchKeyValue(g_iZone, "capture_delay", "1.1");
		DispatchKeyValue(g_iZone, "capture_delay_offset", "0.025");
		// DispatchKeyValue(g_iZone, "texture", "tools/toolstrigger");
		// SetEntProp(capture, Prop_Data, "m_nCapturePoint", index+1);
		SetEntProp(g_iZone, Prop_Data, "m_iTeamNum", 3);
		if (g_bIsCTF())
			DispatchKeyValueVector(g_iZone, "origin", g_vCTFRedFlagPos);
		else
			DispatchKeyValueVector(g_iZone, "origin", flPos);
		SetEntProp(g_iZone, Prop_Data, "m_iInitialTeamNum", 3);
		SetEntityModel(g_iZone, MDL_ROBOTHOLOGRAM);
		
		DispatchSpawn(g_iZone);
		ActivateEntity(g_iZone);
		
		AcceptEntityInput(g_iZone, "Enable");
		SetEntProp(g_iZone, Prop_Send, "m_nSolidType", 2);
		
		int iEffects = GetEntProp(g_iZone, Prop_Send, "m_fEffects");
		iEffects |= 32;
		SetEntProp(g_iZone, Prop_Send, "m_fEffects", iEffects);
		
		if (g_bIsCTF())
			TeleportEntity(g_iZone, g_vCTFRedFlagPos, NULL_VECTOR, NULL_VECTOR);
		else
			TeleportEntity(g_iZone, flPos, NULL_VECTOR, NULL_VECTOR);
		
		if (!g_bIsCTF())
		{
			float min[3], max[3];
			GetEntPropVector(iParent, Prop_Send, "m_vecMins", min);
			GetEntPropVector(iParent, Prop_Send, "m_vecMaxs", max);
			SetEntPropVector(g_iZone, Prop_Send, "m_vecMins", min);
			SetEntPropVector(g_iZone, Prop_Send, "m_vecMaxs", max);
			
			// SetVariantString("!activator");
			// AcceptEntityInput(g_iZone, "SetParent", iParent);
		}
		
		PrintToServer("%s Spawned capture zone (%i) and parented (%i)", LOG_TAG, g_iZone, iParent);
	}
	
	else
		LogError("Could not create func_capturezone.");
}

stock bool AOT_BombShouldBeAtPoint()
{
	return (!g_bIsKOTH() || (g_bIsKOTH() && (g_iKOTHPointOwner == -1 || g_iKOTHPointOwner == TEAM_HUMANS || g_bKOTHHumansCapping)));
}