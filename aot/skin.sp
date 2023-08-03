/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public Action Skin_PIA(Event hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iClient = GetClientOfUserId(GetEventInt(hEvent, "userid"));
	if (!StrEqual(g_sCurrentSkin, "") && IsFakeClient(iClient) && g_bSkinApplied[iClient] && TF2_GetPlayerClass(iClient) != TFClass_Spy)
	{
		// int iEntity = -1;
		// while ((iEntity = FindEntityByClassname(iEntity, "tf_wearable")) != -1)
		// {
		// 	if (iEntity > 0 && IsValidEntity(iEntity))
		// 	{
		// 		int iOwner = GetEntPropEnt(iEntity, Prop_Send, "m_hOwnerEntity");
		// 		if (iOwner == iClient)
		// 			if (IsValidEntity(iEntity))
		// 				AcceptEntityInput(iEntity, "Kill");
		// 	}
		// }
		
		Handle hItem = TF2Items_CreateItem(OVERRIDE_ALL | FORCE_GENERATION);
		TF2Items_SetClassname(hItem, "tf_wearable");
		TF2Items_SetItemIndex(hItem, 30601);
		TF2Items_SetQuality(hItem, 6);
		TF2Items_SetLevel(hItem, 1);
		
		int iItem = TF2Items_GiveNamedItem(iClient, hItem);
		delete(hItem);
		
		SDKCall(g_hSDKEquipWearable, iClient, iItem);
		
		SetEntProp(iClient, Prop_Send, "m_nRenderFX", 6);
		SetEntProp(iItem, Prop_Data, "m_nModelIndexOverrides", PrecacheModel(g_sCurrentSkin));
		SetEntProp(iItem, Prop_Send, "m_bValidatedAttachedEntity", 1);
	}
}

public Action Skin_ChangeClass(Event hEvent, const char[] sEventName, bool bDontBroadcast)
{
	int iClient = GetClientOfUserId(GetEventInt(hEvent, "userid"));
	if (IsFakeClient(iClient))
		Client_ApplySkin(iClient, g_sCurrentSkin);
}

public void Client_ApplySkin(int iClient, const char[] sModel)
{
	SetVariantString(sModel);
	AcceptEntityInput(iClient, "SetCustomModel");
	
	SetEntProp(iClient, Prop_Send, "m_bUseClassAnimations", 1);
	g_bSkinApplied[iClient] = true;
}