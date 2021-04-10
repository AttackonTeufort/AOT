/**
 *		
 *		Attack on Teufort
 *		Copyright (C) 2021 Titan.TF [https://titan.tf]
 *		
 *		This file is part of the Attack on Teufort Plugin.
 *		CONFIDENTIAL PROPERTY OF TITAN.TF — DO NOT DISTRIBUTE.
 *		
**/

public void Hook_TankSpawned(int iTank)
{
	g_iBotsTanksSpawned++;
	
	int iCart = -1;
	while ((iCart = FindEntityByClassname(iCart, "func_tracktrain")) != -1)
	{
		SetVariantString("!activator");
		AcceptEntityInput(iTank, "SetParent", iCart);
		PrintToServer("%s Parented tank (%i) to payload cart (%i).", LOG_TAG, iTank, iCart);
	}
}